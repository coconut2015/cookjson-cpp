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
#ifndef COOKJSON_UTILITIES_H
#define COOKJSON_UTILITIES_H

#include <cstddef>
#include <cstdint>
#include <string>

#include "encoding.h"
#include "exception.h"
#include "string.h"

namespace cookjson
{

/**
 * Convert a text from UTF-8 to UTF-16.
 *
 * @param   text
 *          the text.
 * @return  the same text in UTF-16, in the byte order of the machine.
 * @throws  JsonException
 *          with JsonError::SYNTAX if the text is not valid UTF-8.
 * @since   1.0
 */
inline std::u16string
toUtf16 (const StringRef& text)
{
    if (!isValidText (text.begin (), text.end ()))
    {
        throw JsonException (JsonError::SYNTAX, "the text is not valid UTF-8");
    }

    // Each character starts with a byte that is not 10xxxxxx, and needs two
    // code units if it has 4 bytes.
    std::size_t size = 0;
    for (char ch : text)
    {
        const unsigned int byte = static_cast<unsigned char> (ch);
        size += static_cast<std::size_t> ((byte & 0xc0) != 0x80) + static_cast<std::size_t> (byte >= 0xf0);
    }

    std::u16string result (size, u'\0');
    std::size_t out = 0;
    for (const char* pos = text.begin (); pos != text.end ();)
    {
        const std::uint32_t first = static_cast<unsigned char> (*pos++);
        if (first < 0x80)
        {
            result[out++] = static_cast<char16_t> (first);
            continue;
        }
        const int extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        std::uint32_t code = first & (0x3fu >> extra);
        for (int i = 0; i < extra; ++i)
        {
            code = (code << 6) | (static_cast<unsigned char> (*pos++) & 0x3fu);
        }
        if (code >= 0x10000)
        {
            code -= 0x10000;
            result[out++] = static_cast<char16_t> (0xd800 + (code >> 10));
            code = 0xdc00 + (code & 0x3ff);
        }
        result[out++] = static_cast<char16_t> (code);
    }
    return result;
}

/**
 * Convert a text from UTF-16 to UTF-8.
 *
 * @param   text
 *          the text, in the byte order of the machine.
 * @return  the same text in UTF-8.
 * @throws  JsonException
 *          with JsonError::SYNTAX if the text is not valid UTF-16, since it
 *          has an unpaired surrogate.
 * @since   1.0
 */
inline std::string
toUtf8 (const Utf16StringRef& text)
{
    if (!isValidText (text.begin (), text.end ()))
    {
        throw JsonException (JsonError::SYNTAX, "the text is not valid UTF-16");
    }

    // A pair of surrogates has 4 bytes, so each of them counts as 2.
    std::size_t size = 0;
    for (char16_t ch : text)
    {
        size += ch < 0x80 ? 1 : ch < 0x800 || (ch >= 0xd800 && ch <= 0xdfff) ? 2 : 3;
    }

    std::string result (size, '\0');
    std::size_t out = 0;
    for (const char16_t* pos = text.begin (); pos != text.end ();)
    {
        std::uint32_t code = *pos++;
        if (code < 0x80)
        {
            result[out++] = static_cast<char> (code);
            continue;
        }
        if (code < 0x800)
        {
            result[out++] = static_cast<char> (0xc0 | (code >> 6));
        }
        else
        {
            if (code >= 0xd800 && code <= 0xdfff)
            {
                code = 0x10000 + ((code - 0xd800) << 10) + (static_cast<std::uint32_t> (*pos++) - 0xdc00);
                result[out++] = static_cast<char> (0xf0 | (code >> 18));
                result[out++] = static_cast<char> (0x80 | ((code >> 12) & 0x3f));
            }
            else
            {
                result[out++] = static_cast<char> (0xe0 | (code >> 12));
            }
            result[out++] = static_cast<char> (0x80 | ((code >> 6) & 0x3f));
        }
        result[out++] = static_cast<char> (0x80 | (code & 0x3f));
    }
    return result;
}

}   // namespace cookjson

#endif  // COOKJSON_UTILITIES_H
