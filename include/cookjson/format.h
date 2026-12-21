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
#ifndef COOKJSON_FORMAT_H
#define COOKJSON_FORMAT_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

#include "buffer.h"
#include "number.h"

namespace cookjson
{

/**
 * Converts numbers to the text of JSON.  It does not depend on the locale.
 *
 * A double gets the fewest digits that are still read as the same number, with
 * the algorithm in "The Schubfach way to render doubles" by Raffaello Giulietti
 * (2021).
 */
class NumberFormatter
{
public:
    /** The space that format () needs for any number. */
    static const std::size_t MAX_SIZE = 32;

    /** The space that formatInteger () needs for any double. */
    static const std::size_t MAX_INTEGER_SIZE = 320;

    /**
     * Write an integer.
     *
     * @param   value
     *          the number.
     * @param   out
     *          where to write it.  It needs space for MAX_SIZE characters.
     * @return  the end of the number.
     */
    template<class Char>
    static Char*
    format (std::uint64_t value, Char* out)
    {
        // Two digits at a time are faster.
        static const char pairs[] =
            "0001020304050607080910111213141516171819"
            "2021222324252627282930313233343536373839"
            "4041424344454647484950515253545556575859"
            "6061626364656667686970717273747576777879"
            "8081828384858687888990919293949596979899";

        Char* const end = out + countDigits (value);
        Char* pos = end;
        while (value >= 100)
        {
            const std::size_t pair = static_cast<std::size_t> (value % 100) * 2;
            value /= 100;
            *--pos = static_cast<Char> (pairs[pair + 1]);
            *--pos = static_cast<Char> (pairs[pair]);
        }
        if (value >= 10)
        {
            *--pos = static_cast<Char> (pairs[value * 2 + 1]);
            *--pos = static_cast<Char> (pairs[value * 2]);
        }
        else
        {
            *--pos = static_cast<Char> ('0' + value);
        }
        return end;
    }

    /** Write an integer, see the function for std::uint64_t. */
    template<class Char>
    static Char*
    format (std::int64_t value, Char* out)
    {
        std::uint64_t magnitude = static_cast<std::uint64_t> (value);
        if (value < 0)
        {
            *out++ = '-';
            magnitude = 0 - magnitude;
        }
        return format (magnitude, out);
    }

    /**
     * Write a double.  It has a fraction or an exponent, also if it is an
     * integer, such as 2.0.
     *
     * @param   value
     *          the number, which must be finite.
     * @param   out
     *          where to write it.  It needs space for MAX_SIZE characters.
     * @return  the end of the number.
     */
    template<class Char>
    static Char*
    format (double value, Char* out)
    {
        char digits[20];
        int point;
        const int count = getDigits (value, out, digits, point);
        return formatDigits (digits, count, point, out);
    }

    /**
     * Write a double rounded to a number of decimal places, as format () does.
     * Halfway cases are rounded to even digits, as printf () does.  A number
     * that is rounded to 0 is 0.0, with the sign of the value.
     *
     * @param   value
     *          the number, which must be finite.
     * @param   places
     *          the most digits after the decimal point.
     * @param   out
     *          where to write it.  It needs space for MAX_SIZE characters.
     * @return  the end of the number.
     */
    template<class Char>
    static Char*
    format (double value, unsigned int places, Char* out)
    {
        char digits[20];
        int point;
        int count = getDigits (value, out, digits, point);
        // places can be larger than an int.  roundDigits () gets fewer than
        // the digits after the point, which are at most a few hundred.
        if (count - point > 0 && static_cast<unsigned int> (count - point) > places)
        {
            count = roundDigits (value, places, digits, count, point);
        }
        return formatDigits (digits, count, point, out);
    }

    /**
     * Write a double that is an integer without a fraction or an exponent.
     *
     * @param   value
     *          the number, which must be finite and an integer.
     * @param   out
     *          where to write it.  It needs space for MAX_INTEGER_SIZE
     *          characters.
     * @return  the end of the number.
     */
    template<class Char>
    static Char*
    formatInteger (double value, Char* out)
    {
        char digits[20];
        int point;
        const int count = getDigits (value, out, digits, point);
        out = append (digits, digits + count, out);
        return appendZeros (point - count, out);
    }

private:
    typedef DoubleConverter::UInt128    UInt128;

    static_assert (std::numeric_limits<double>::is_iec559 && sizeof (double) == sizeof (std::uint64_t),
                   "double must have the format of IEEE 754");

    static const int MAX_LIMBS = 28;

    /** Write digits with a fraction or an exponent.  No digits are 0.0. */
    template<class Char>
    static Char*
    formatDigits (const char* digits, int count, int point, Char* out)
    {
        if (count == 0)
        {
            *out++ = '0';
            *out++ = '.';
            *out++ = '0';
            return out;
        }
        if (point > 16 || point < -3)
        {
            *out++ = static_cast<Char> (digits[0]);
            if (count > 1)
            {
                *out++ = '.';
                out = append (digits + 1, digits + count, out);
            }
            *out++ = 'e';
            return format (static_cast<std::int64_t> (point - 1), out);
        }
        if (point <= 0)
        {
            *out++ = '0';
            *out++ = '.';
            out = appendZeros (-point, out);
            return append (digits, digits + count, out);
        }
        if (point >= count)
        {
            out = append (digits, digits + count, out);
            out = appendZeros (point - count, out);
            *out++ = '.';
            *out++ = '0';
            return out;
        }
        out = append (digits, digits + point, out);
        *out++ = '.';
        return append (digits + point, digits + count, out);
    }

    /**
     * Round the shortest digits of a value to a number of decimal places.
     *
     * The shortest digits are rounded as the value would be, since a shorter
     * number between them and the value would be read as the value too.  The
     * only exception is digits that end in the 5 of a halfway case.
     *
     * @return  the new number of digits, without zeros at the end, or 0.
     */
    static int
    roundDigits (double value, unsigned int places, char* digits, int count, int& point)
    {
        // The first digit that is removed.
        const int first = point + static_cast<int> (places);
        if (first < 0)
        {
            return 0;       // less than half of the last place
        }
        bool up = digits[first] > '5' || (digits[first] == '5' && first + 1 < count);
        if (digits[first] == '5' && first + 1 == count)
        {
            const int order = compareWithDigits (value, digits, count, point);
            up = order > 0 || (order == 0 && first > 0 && (digits[first - 1] - '0') % 2 != 0);
        }
        count = first;
        if (up)
        {
            while (count > 0 && digits[count - 1] == '9')
            {
                --count;
            }
            if (count == 0)
            {
                digits[0] = '1';
                ++point;
                return 1;
            }
            ++digits[count - 1];
        }
        while (count > 0 && digits[count - 1] == '0')
        {
            --count;
        }
        return count;
    }

    /** Multiply a number in limbs by a small number. */
    static void
    multiplyLimbs (std::uint32_t* limbs, std::uint32_t factor)
    {
        std::uint64_t carry = 0;
        for (int i = 0; i < MAX_LIMBS; ++i)
        {
            carry += static_cast<std::uint64_t> (limbs[i]) * factor;
            limbs[i] = static_cast<std::uint32_t> (carry);
            carry >>= 32;
        }
    }

    /** Multiply a number in limbs by a power of 2. */
    static void
    shiftLimbs (std::uint32_t* limbs, int shift)
    {
        for (; shift >= 16; shift -= 16)
        {
            multiplyLimbs (limbs, 1u << 16);
        }
        multiplyLimbs (limbs, 1u << shift);
    }

    /**
     * Compare the magnitude of a value with its digits exactly.
     *
     * @return  a negative number, 0 or a positive number if the value is
     *          smaller, the same or larger.
     */
    COOKJSON_NOINLINE static int
    compareWithDigits (double value, const char* digits, int count, int point)
    {
        std::uint64_t bits;
        std::memcpy (&bits, &value, sizeof (bits));
        const int biased = static_cast<int> ((bits >> 52) & 0x7ff);
        std::uint64_t c = bits & ((static_cast<std::uint64_t> (1) << 52) - 1);
        int q = 1 - 1075;
        if (biased != 0)
        {
            c |= static_cast<std::uint64_t> (1) << 52;
            q = biased - 1075;
        }

        // The value is c * 2^q, and the digits are m * 10^-k, with k > 0.  So
        // compare c * 5^k * 2^(q + k) with m.
        std::uint64_t m = 0;
        for (int i = 0; i < count; ++i)
        {
            m = m * 10 + static_cast<std::uint64_t> (digits[i] - '0');
        }
        const int k = count - point;
        std::uint32_t left[MAX_LIMBS] = { static_cast<std::uint32_t> (c), static_cast<std::uint32_t> (c >> 32) };
        std::uint32_t right[MAX_LIMBS] = { static_cast<std::uint32_t> (m), static_cast<std::uint32_t> (m >> 32) };
        for (int i = 0; i < k; ++i)
        {
            multiplyLimbs (left, 5);
        }
        if (q + k >= 0)
        {
            shiftLimbs (left, q + k);
        }
        else
        {
            shiftLimbs (right, -(q + k));
        }
        for (int i = MAX_LIMBS - 1; i >= 0; --i)
        {
            if (left[i] != right[i])
            {
                return left[i] < right[i] ? -1 : 1;
            }
        }
        return 0;
    }

    static int
    countDigits (std::uint64_t value)
    {
        static const std::uint64_t powers[] =
        {
            0, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000, 10000000000,
            100000000000, 1000000000000, 10000000000000, 100000000000000, 1000000000000000,
            10000000000000000, 100000000000000000, 1000000000000000000, 10000000000000000000ull
        };
        // 1233 / 4096 is about log10 (2), so this is the count, or one less.
        const int count = ((64 - DoubleConverter::countLeadingZeros (value | 1)) * 1233) >> 12;
        return count + (value >= powers[count] ? 1 : 0);
    }

    template<class Char>
    static Char*
    append (const char* begin, const char* end, Char* out)
    {
        for (; begin != end; ++begin)
        {
            *out++ = static_cast<Char> (*begin);
        }
        return out;
    }

    template<class Char>
    static Char*
    appendZeros (int count, Char* out)
    {
        for (; count > 0; --count)
        {
            *out++ = '0';
        }
        return out;
    }

    /**
     * Write the sign, and get the digits.
     *
     * @param   value
     *          the number.
     * @param   out
     *          where to write the sign.  This is moved behind it.
     * @param   digits
     *          the digits, without zeros at the end.
     * @param   point
     *          the number of digits before the decimal point.
     * @return  the number of digits.
     */
    template<class Char>
    static int
    getDigits (double value, Char*& out, char* digits, int& point)
    {
        std::uint64_t bits;
        std::memcpy (&bits, &value, sizeof (bits));
        if ((bits >> 63) != 0)
        {
            *out++ = '-';
        }
        bits &= ~(static_cast<std::uint64_t> (1) << 63);
        int exponent = 0;
        std::uint64_t decimal = bits == 0 ? 0 : toDecimal (bits, exponent);
        if (decimal != 0)
        {
            // Short numbers such as 0.5 have many zeros here.
            removeZeros (decimal, exponent, 100000000, 8);
            removeZeros (decimal, exponent, 10000, 4);
            removeZeros (decimal, exponent, 100, 2);
            removeZeros (decimal, exponent, 10, 1);
        }
        const int count = static_cast<int> (format (decimal, digits) - digits);
        point = count + exponent;
        return count;
    }

    /** Remove zeros at the end, if there are as many as the power has. */
    static void
    removeZeros (std::uint64_t& decimal, int& exponent, std::uint64_t power, int count)
    {
        const std::uint64_t rest = decimal / power;
        if (rest * power == decimal)
        {
            decimal = rest;
            exponent += count;
        }
    }

    /** Get the shortest decimal * 10^exponent for the bits of a positive double. */
    static std::uint64_t
    toDecimal (std::uint64_t bits, int& exponent)
    {
        const std::uint64_t fraction = bits & ((static_cast<std::uint64_t> (1) << 52) - 1);
        const int biased = static_cast<int> (bits >> 52);

        // The number is c * 2^q.
        std::uint64_t c = fraction;
        int q = 1 - 1075;
        if (biased != 0)
        {
            c |= static_cast<std::uint64_t> (1) << 52;
            q = biased - 1075;
            if (q <= 0 && q > -53 && (c & ((static_cast<std::uint64_t> (1) << -q) - 1)) == 0)
            {
                return c >> -q;     // an integer below 2^53
            }
        }

        // All numbers between the middles to the next doubles are read as this
        // one.  The middles are too if c is even.  The lower one is closer at a
        // power of 2.  These are multiplied by 4 to have integers.
        const bool closer = fraction == 0 && biased > 1;
        const std::uint64_t odd = c & 1;
        const int k = floorDivide (q * 1262611 - (closer ? 524031 : 0), 22);    // floor (log10 (interval))
        const int shift = q + floorDivide (-k * 1741647, 19) + 1;
        const UInt128 power = getPower (-k);
        const std::uint64_t lower = multiply (power, (4 * c - 2 + (closer ? 1 : 0)) << shift) + odd;
        const std::uint64_t middle = multiply (power, (4 * c) << shift);
        const std::uint64_t upper = multiply (power, (4 * c + 2) << shift) - odd;

        const std::uint64_t s = middle / 4;
        if (s >= 10)
        {
            // with one digit less
            const std::uint64_t tens = s / 10;
            const bool below = lower <= 40 * tens;
            const bool above = 40 * tens + 40 <= upper;
            if (below != above)
            {
                exponent = k + 1;
                return tens + (above ? 1 : 0);
            }
        }
        exponent = k;
        const bool below = lower <= 4 * s;
        const bool above = 4 * s + 4 <= upper;
        if (below != above)
        {
            return s + (above ? 1 : 0);
        }
        // Both are possible, so get the closest, or the even one.
        const std::uint64_t half = 4 * s + 2;
        return s + (middle > half || (middle == half && (s & 1) != 0) ? 1 : 0);
    }

    /** Divide by 2^shift, and round down. */
    static int
    floorDivide (int value, int shift)
    {
        return value >= 0 ? value >> shift : -((-value + (1 << shift) - 1) >> shift);
    }

    /**
     * Get the upper 64 bits of a product with 192 bits.  The last bit is set if
     * the rest is not 0.
     */
    static std::uint64_t
    multiply (const UInt128& power, std::uint64_t value)
    {
        const UInt128 low = DoubleConverter::multiply (power.low, value);
        UInt128 high = DoubleConverter::multiply (power.high, value);
        high.low += low.high;
        if (high.low < low.high)
        {
            ++high.high;
        }
        return high.high | (high.low > 1 ? 1 : 0);
    }

    /** Get the first 128 bits of 5^exponent, rounded up. */
    static UInt128
    getPower (int exponent)
    {
        if (exponent < DoubleConverter::MIN_EXPONENT || exponent > DoubleConverter::MAX_EXPONENT)
        {
            return computePower (exponent);
        }
        UInt128 power = DoubleConverter::getPower (exponent);
        if (exponent > 55)
        {
            ++power.low;        // These are not exact, and rounded down.
        }
        return power;
    }

    /**
     * Compute the power for exponents that are not in the table.  Numbers that
     * are so large or small are rare, and a table for them would be large.
     */
    COOKJSON_NOINLINE static UInt128
    computePower (int exponent)
    {
        std::uint32_t limbs[MAX_LIMBS] = {};        // the lowest is first
        if (exponent > 0)
        {
            limbs[0] = 1;
            for (int i = 0; i < exponent; ++i)
            {
                std::uint64_t carry = 0;
                for (std::uint32_t& limb : limbs)
                {
                    carry += static_cast<std::uint64_t> (limb) * 5;
                    limb = static_cast<std::uint32_t> (carry);
                    carry >>= 32;
                }
            }
        }
        else
        {
            // Divide a power of 2 that leaves more than 128 bits.
            limbs[MAX_LIMBS - 1] = static_cast<std::uint32_t> (1) << 31;
            for (int i = 0; i < -exponent; ++i)
            {
                std::uint64_t rest = 0;
                for (int j = MAX_LIMBS - 1; j >= 0; --j)
                {
                    rest = (rest << 32) | limbs[j];
                    limbs[j] = static_cast<std::uint32_t> (rest / 5);
                    rest %= 5;
                }
            }
        }

        int top = MAX_LIMBS - 1;
        while (limbs[top] == 0)
        {
            --top;
        }
        // Move the highest bit to the top of 128 bits.  5 limbs have all of them.
        const std::uint64_t first = (static_cast<std::uint64_t> (limbs[top]) << 32) | limbs[top - 1];
        const std::uint64_t second = (static_cast<std::uint64_t> (limbs[top - 2]) << 32) | limbs[top - 3];
        const int zeros = DoubleConverter::countLeadingZeros (first);
        // Shifting twice also works for 0.
        const std::uint64_t third = static_cast<std::uint64_t> (limbs[top - 4]) << 32;
        return UInt128 { (first << zeros) | (second >> 1 >> (63 - zeros)),
                         ((second << zeros) | (third >> 1 >> (63 - zeros))) + 1 };
    }
};

}   // namespace cookjson

#endif  // COOKJSON_FORMAT_H
