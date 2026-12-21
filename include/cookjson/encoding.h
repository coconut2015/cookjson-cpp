/*
 * Copyright (c) 2026 Heng Yuan
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#ifndef COOKJSON_ENCODING_H
#define COOKJSON_ENCODING_H

#include <cstddef>

#include "buffer.h"
#include "exception.h"
#include "scan.h"

namespace cookjson
{

/** Check if a byte is in a range. */
inline bool
isByteIn (char ch, unsigned int first, unsigned int last)
{
    const unsigned int value = static_cast<unsigned char> (ch);
    return value >= first && value <= last;
}

/**
 * Check if a text is valid UTF-8, without overlong forms, surrogates and code
 * points above 10ffff.
 */
inline bool
isValidText (const char* pos, const char* end)
{
    typedef CharBlock<char> Block;

    while (pos != end)
    {
        const std::size_t size = static_cast<std::size_t> (end - pos);
        if (size >= Block::SIZE && (Block::load (pos) & Block::HIGH_BITS) == 0)
        {
            pos += Block::SIZE;
            continue;
        }
        const unsigned int first = static_cast<unsigned char> (*pos);
        if (first < 0x80)
        {
            ++pos;
        }
        else if (first >= 0xe1 && first <= 0xef)
        {
            // For ed, the others are surrogates.
            if (size < 3 || !isByteIn (pos[1], 0x80, first == 0xed ? 0x9f : 0xbf) || !isByteIn (pos[2], 0x80, 0xbf))
            {
                return false;
            }
            pos += 3;
        }
        else if (first >= 0xc2 && first <= 0xdf)
        {
            if (size < 2 || !isByteIn (pos[1], 0x80, 0xbf))
            {
                return false;
            }
            pos += 2;
        }
        else if (first == 0xe0)
        {
            if (size < 3 || !isByteIn (pos[1], 0xa0, 0xbf) || !isByteIn (pos[2], 0x80, 0xbf))
            {
                return false;
            }
            pos += 3;
        }
        else
        {
            if (first < 0xf0 || first > 0xf4 || size < 4 ||
                !isByteIn (pos[1], first == 0xf0 ? 0x90 : 0x80, first == 0xf4 ? 0x8f : 0xbf) ||
                !isByteIn (pos[2], 0x80, 0xbf) || !isByteIn (pos[3], 0x80, 0xbf))
            {
                return false;
            }
            pos += 4;
        }
    }
    return true;
}

/** Check if a text is valid UTF-16, without unpaired surrogates. */
inline bool
isValidText (const char16_t* pos, const char16_t* end)
{
    while (pos != end)
    {
        const char16_t ch = *pos++;
        if (ch >= 0xd800 && ch <= 0xdfff)
        {
            if (ch >= 0xdc00 || pos == end || *pos < 0xdc00 || *pos > 0xdfff)
            {
                return false;
            }
            ++pos;
        }
    }
    return true;
}

/**
 * Throw an exception with JsonError::SYNTAX if a text is not valid UTF-8.
 */
COOKJSON_NOINLINE inline void
checkText (const char* pos, const char* end)
{
    if (!isValidText (pos, end))
    {
        throw JsonException (JsonError::SYNTAX, "the text is not valid UTF-8");
    }
}

/**
 * Throw an exception with JsonError::SYNTAX if a text is not valid UTF-16.
 */
COOKJSON_NOINLINE inline void
checkText (const char16_t* pos, const char16_t* end)
{
    if (!isValidText (pos, end))
    {
        throw JsonException (JsonError::SYNTAX, "the text is not valid UTF-16");
    }
}

}   // namespace cookjson

#endif  // COOKJSON_ENCODING_H
