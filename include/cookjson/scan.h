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
#ifndef COOKJSON_SCAN_H
#define COOKJSON_SCAN_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

#if defined (_MSC_VER)
#include <intrin.h>
#endif

/*
 * Functions that look at 8 bytes at a time: 8 characters of UTF-8, or 4 code
 * units of UTF-16.
 */

// Whether the first character in memory is in the low bits of an integer, and
// there is a function to find it.
#if defined (__GNUC__) && defined (__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define COOKJSON_FIND_LOW_BIT 1
#elif defined (_MSC_VER) && (defined (_M_X64) || defined (_M_ARM64))
#define COOKJSON_FIND_LOW_BIT 1
#else
#define COOKJSON_FIND_LOW_BIT 0
#endif

namespace cookjson
{

#if COOKJSON_FIND_LOW_BIT
/** Count the zero bits below the lowest bit.  The value must not be 0. */
inline std::size_t
countTrailingZeros (std::uint64_t value)
{
#if defined (__GNUC__)
    return static_cast<std::size_t> (__builtin_ctzll (value));
#else
    unsigned long index;
    _BitScanForward64 (&index, value);
    return index;
#endif
}
#endif

/** Operations on the characters in a 64-bit integer. */
template<class Char>
struct CharBlock
{
    /** The number of characters. */
    static const std::size_t SIZE = sizeof (std::uint64_t) / sizeof (Char);

    /** An integer with 1 in each character. */
    static const std::uint64_t ONES = sizeof (Char) == 1 ? 0x0101010101010101ull : 0x0001000100010001ull;

    /** An integer with the high bit of each character. */
    static const std::uint64_t HIGH_BITS = ONES << (8 * sizeof (Char) - 1);

    /** Load characters, which do not have to be aligned. */
    static std::uint64_t
    load (const Char* pos)
    {
        std::uint64_t value;
        std::memcpy (&value, pos, sizeof (value));
        return value;
    }

    /**
     * Find characters that are below a limit, which is at most 0x80.
     *
     * @return  an integer that has the high bit of the lowest such character,
     *          and no bits below it.  It is 0 if there is none.  Characters
     *          above the first one can be wrong.
     */
    static std::uint64_t
    findBelow (std::uint64_t block, std::uint64_t limit)
    {
        return (block - ONES * limit) & ~block & HIGH_BITS;
    }
};

/**
 * Find the first character that cannot be in the middle of a string: a quote,
 * a backslash, or a control character.
 *
 * @return  the position of the character, or end.
 */
template<class Char>
inline const Char*
findStringEnd (const Char* pos, const Char* end)
{
    typedef CharBlock<Char> Block;
    typedef typename std::make_unsigned<Char>::type Unsigned;

    while (static_cast<std::size_t> (end - pos) >= Block::SIZE)
    {
        const std::uint64_t block = Block::load (pos);
        const std::uint64_t found = Block::findBelow (block, 0x20) |
                                    Block::findBelow (block ^ (Block::ONES * '"'), 1) |
                                    Block::findBelow (block ^ (Block::ONES * '\\'), 1);
        if (found != 0)
        {
#if COOKJSON_FIND_LOW_BIT
            return pos + countTrailingZeros (found) / (8 * sizeof (Char));
#else
            break;
#endif
        }
        pos += Block::SIZE;
    }
    while (pos != end && *pos != '"' && *pos != '\\' && static_cast<Unsigned> (*pos) >= 0x20)
    {
        ++pos;
    }
    return pos;
}

#if COOKJSON_FIND_LOW_BIT
/** Load 1 to 7 characters of UTF-8.  The others are 0. */
inline std::uint64_t
loadPart (const char* pos, std::size_t size)
{
    if (size >= 4)
    {
        // These overlap, with the same bits.
        std::uint32_t first;
        std::uint32_t last;
        std::memcpy (&first, pos, sizeof (first));
        std::memcpy (&last, pos + size - 4, sizeof (last));
        return first | (static_cast<std::uint64_t> (last) << (8 * (size - 4)));
    }
    return static_cast<std::uint64_t> (static_cast<unsigned char> (pos[0])) |
           (static_cast<std::uint64_t> (static_cast<unsigned char> (pos[size / 2])) << (8 * (size / 2))) |
           (static_cast<std::uint64_t> (static_cast<unsigned char> (pos[size - 1])) << (8 * (size - 1)));
}

/** Load 1 to 3 code units of UTF-16.  The others are 0. */
inline std::uint64_t
loadPart (const char16_t* pos, std::size_t size)
{
    return static_cast<std::uint64_t> (pos[0]) |
           (static_cast<std::uint64_t> (pos[size / 2]) << (16 * (size / 2))) |
           (static_cast<std::uint64_t> (pos[size - 1]) << (16 * (size - 1)));
}
#endif

/**
 * Copy the characters before the first one that findStringEnd () finds.
 *
 * @param   pos
 *          the first character.
 * @param   end
 *          the end of the characters.
 * @param   out
 *          where to copy to.  It needs space for CharBlock::SIZE characters
 *          more than there are.  This is moved behind the copy.
 * @return  the position of the character, or end.
 */
template<class Char>
inline const Char*
copyStringPart (const Char* pos, const Char* end, Char*& out)
{
#if COOKJSON_FIND_LOW_BIT
    typedef CharBlock<Char> Block;

    while (pos != end)
    {
        const std::size_t size = static_cast<std::size_t> (end - pos);
        const bool full = size >= Block::SIZE;
        const std::uint64_t block = full ? Block::load (pos) : loadPart (pos, size);
        std::memcpy (out, &block, sizeof (block));
        // The zeros after a part are found too.
        const std::uint64_t found = Block::findBelow (block, 0x20) |
                                    Block::findBelow (block ^ (Block::ONES * '"'), 1) |
                                    Block::findBelow (block ^ (Block::ONES * '\\'), 1);
        if (found != 0)
        {
            const std::size_t count = countTrailingZeros (found) / (8 * sizeof (Char));
            out += count;
            return pos + count;
        }
        pos += Block::SIZE;
        out += Block::SIZE;
    }
    return end;
#else
    const Char* const next = findStringEnd (pos, end);
    out = std::copy (pos, next, out);
    return next;
#endif
}

/**
 * Skip spaces in steps of several characters, such as the indentation of a
 * line.
 *
 * @return  a position that can still be at a space.
 */
template<class Char>
inline const Char*
skipIndentation (const Char* pos, const Char* end)
{
    typedef CharBlock<Char> Block;

    while (static_cast<std::size_t> (end - pos) >= Block::SIZE)
    {
        const std::uint64_t other = Block::load (pos) ^ (Block::ONES * ' ');
        if (other != 0)
        {
#if COOKJSON_FIND_LOW_BIT
            pos += countTrailingZeros (other) / (8 * sizeof (Char));
#endif
            break;
        }
        pos += Block::SIZE;
    }
    return pos;
}

}   // namespace cookjson

#endif  // COOKJSON_SCAN_H
