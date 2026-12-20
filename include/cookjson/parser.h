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
#ifndef COOKJSON_PARSER_H
#define COOKJSON_PARSER_H

#include <cfloat>
#include <clocale>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>

#include "event.h"
#include "exception.h"
#include "string.h"

namespace cookjson
{

/**
 * The character type of a source: its char_type, or char if it has none.
 */
template<class Source>
struct SourceChar
{
private:
    template<class S>
    static typename S::char_type test (typename S::char_type*);
    template<class S>
    static char test (...);

public:
    /** The character type. */
    typedef decltype (test<Source> (nullptr)) type;
};

/**
 * A pull parser for UTF-8 or UTF-16 JSON text, similar to javax.json.stream.JsonParser.
 *
 *     while (parser.hasNext ())
 *     {
 *         switch (parser.next ())
 *         {
 *             ...
 *         }
 *     }
 *
 * Strings and numbers that are inside a single chunk of the source and have
 * no escape sequences are not copied.  Others are assembled in a buffer that
 * comes from the allocator and is reused.
 *
 * The source decides the encoding.  With a source of char16_t, such as
 * Utf16MemorySource, both the input and the strings are UTF-16.  Nothing is
 * converted between the encodings.
 *
 * The parser checks the JSON syntax, but not whether the characters in
 * strings are valid UTF-8 or UTF-16.
 *
 * @tparam  Source
 *          the input, such as MemorySource.  See source.h.
 * @tparam  Allocator
 *          a standard allocator for any type.  It is rebound as needed.
 */
template<class Source, class Allocator = std::allocator<char> >
class JsonParser
{
public:
    /** The type of the source. */
    typedef Source  source_type;
    /** The type of the allocator. */
    typedef Allocator   allocator_type;
    /** The character type: char for UTF-8, or char16_t for UTF-16. */
    typedef typename SourceChar<Source>::type   char_type;
    /** The type of the strings returned by getString (). */
    typedef BasicStringRef<char_type>           string_ref_type;

    static_assert (sizeof (char_type) == 1 || sizeof (char_type) == 2,
                   "the source must be UTF-8 or UTF-16");

    /**
     * Constructor.
     *
     * @param   source
     *          the input, which must outlive this parser.
     * @param   allocator
     *          the allocator to copy.
     */
    explicit JsonParser (Source& source, const Allocator& allocator = Allocator ())
    : m_source (source),
      m_scratch (CharAllocator<char_type> (allocator)),
      m_stack (CharAllocator<char> (allocator)),
      m_begin (nullptr),
      m_pos (nullptr),
      m_end (nullptr),
      m_chunkOffset (0),
      m_line (1),
      m_lineOffset (0),
      m_tokenBegin (nullptr),
      m_inToken (false),
      m_eof (false),
      m_integral (false),
      m_allowComments (false),
      m_state (State::ROOT),
      m_event (Event::NONE),
      m_location (Location { 1, 1, 0 })
    {
    }

    JsonParser (const JsonParser&) = delete;
    JsonParser& operator= (const JsonParser&) = delete;

    /** @return  whether line and block comments are allowed. */
    bool isAllowComments () const { return m_allowComments; }

    /**
     * Set whether line and block comments are allowed.  The default is false,
     * since they are not part of JSON.
     *
     * @param   allowComments
     *          whether to allow comments.
     */
    void setAllowComments (bool allowComments) { m_allowComments = allowComments; }

    /**
     * Check if there are more events.
     *
     * @return  false if the root value is complete, or if next () has failed.
     */
    bool
    hasNext () const
    {
        return m_state != State::DONE && m_state != State::FAILED;
    }

    /**
     * Move to the next event.  This invalidates the result of getString ().
     *
     * Nothing is read past the root value, except for the character that ends a
     * number.  Call finish () to check that nothing follows it.
     *
     * @return  the next event.
     * @throws  JsonException
     *          if the input is not valid.  The parser cannot continue.
     */
    Event
    next ()
    {
        if (!hasNext ())
        {
            throw JsonException (JsonError::STATE, "next () called without a next event", m_location);
        }

        const State state = m_state;
        // These stay in place if an exception is thrown.
        m_state = State::FAILED;
        m_event = Event::NONE;
        m_inToken = false;
        m_text = string_ref_type ();
        m_scratch.clear ();

        if (state == State::ROOT)
        {
            skipByteOrderMark ();
        }
        m_event = readEvent (state, nextNonSpace ());
        return m_event;
    }

    /**
     * Check that only white space (and comments, if they are allowed) follows
     * the root value.  This reads the source to its end.
     *
     * @throws  JsonException
     *          if there is anything else, or if the root value is not
     *          complete.
     */
    void
    finish ()
    {
        if (m_state != State::DONE)
        {
            throw stateError ("finish ()");
        }
        const int ch = nextNonSpace ();
        if (ch != END)
        {
            throw unexpected (ch);
        }
    }

    /** @return  the current event. */
    Event getEvent () const { return m_event; }

    /** @return  where the current event starts. */
    const Location& getLocation () const { return m_location; }

    /** @return  the number of objects and arrays that are open. */
    std::size_t getDepth () const { return m_stack.size (); }

    /**
     * Get the text of the current KEY_NAME, VALUE_STRING or VALUE_NUMBER.
     *
     * @return  the text, which is valid until next () or finish () is called
     *          or the parser is destroyed.
     */
    string_ref_type
    getString () const
    {
        if (m_event != Event::KEY_NAME &&
            m_event != Event::VALUE_STRING &&
            m_event != Event::VALUE_NUMBER)
        {
            throw stateError ("getString ()");
        }
        return m_text;
    }

    /**
     * Copy the text of the current KEY_NAME, VALUE_STRING or VALUE_NUMBER.
     *
     * @tparam  Str
     *          any string type with assign (const char_type*, size), such as
     *          std::string, or std::u16string for UTF-16.
     * @param   str
     *          the string to assign the text to.
     */
    template<class Str>
    void
    getString (Str& str) const
    {
        const string_ref_type text = getString ();
        str.assign (text.data (), text.size ());
    }

    /**
     * Check if the current VALUE_NUMBER is written as an integer, which means
     * it has no fraction or exponent.
     *
     * @return  whether the number is an integer of any size.
     */
    bool
    isIntegralNumber () const
    {
        expectNumber ("isIntegralNumber ()");
        return m_integral;
    }

    /**
     * Get the current VALUE_NUMBER as an integer.
     *
     * Unlike the Java API, this does not truncate.
     *
     * @tparam  Int
     *          the integer type.
     * @return  the number.
     * @throws  JsonException
     *          if the number does not fit in the type, or if
     *          isIntegralNumber () is false.
     */
    template<class Int = std::int64_t>
    Int
    getInt () const
    {
        static_assert (std::is_integral<Int>::value && !std::is_same<Int, bool>::value,
                       "getInt () requires an integer type");

        expectNumber ("getInt ()");
        if (!m_integral)
        {
            throw JsonException (JsonError::RANGE, "the number is not an integer", m_location);
        }

        const char_type* p = m_text.begin ();
        const bool negative = *p == '-';
        if (negative)
        {
            ++p;
        }

        std::uintmax_t limit = static_cast<std::uintmax_t> ((std::numeric_limits<Int>::max) ());
        if (negative)
        {
            limit = std::is_signed<Int>::value ? limit + 1 : 0;
        }

        std::uintmax_t value = 0;
        for (; p != m_text.end (); ++p)
        {
            const std::uintmax_t digit = static_cast<std::uintmax_t> (*p - '0');
            if (value > limit / 10 || digit > limit - value * 10)
            {
                throw JsonException (JsonError::RANGE, "the number is out of range", m_location);
            }
            value = value * 10 + digit;
        }

        if (negative && value != 0)
        {
            // -value does not overflow when written this way.
            return static_cast<Int> (-static_cast<std::intmax_t> (value - 1) - 1);
        }
        return static_cast<Int> (value);
    }

    /**
     * Get the current VALUE_NUMBER as a double.
     *
     * @return  the closest double.  Numbers that are too large give infinity,
     *          like BigDecimal.doubleValue () in Java.
     */
    double
    getDouble () const
    {
        expectNumber ("getDouble ()");

        double value;
        if (getSimpleDouble (value))
        {
            return value;
        }

        // strtod () needs a NUL terminated string that has the decimal point
        // of the current locale.
        String<char> number (m_stack.get_allocator ());
        for (const char_type* p = m_text.begin (); p != m_text.end (); ++p)
        {
            if (*p == '.')
            {
                const char* localPoint = std::localeconv ()->decimal_point;
                number.append (localPoint, std::strlen (localPoint));
            }
            else
            {
                number.push_back (static_cast<char> (*p));   // always ASCII
            }
        }
        return std::strtod (number.c_str (), nullptr);
    }

private:
    typedef typename std::make_unsigned<char_type>::type    unsigned_type;
    /** The size of a character, to select the functions for an encoding. */
    typedef std::integral_constant<std::size_t, sizeof (char_type)> CharSize;
    typedef std::integral_constant<std::size_t, 1>          Utf8;
    typedef std::integral_constant<std::size_t, 2>          Utf16;

    template<class Char>
    using CharAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<Char>;
    template<class Char>
    using String = std::basic_string<Char, std::char_traits<Char>, CharAllocator<Char> >;

    enum class State
    {
        ROOT,           // before the root value
        FIRST_KEY,      // after {
        AFTER_KEY,      // after a key name
        FIRST_ELEMENT,  // after [
        AFTER_VALUE,    // after a value in an object or array
        DONE,           // after the root value
        FAILED          // after an exception
    };

    /** Returned instead of a character at the end of the input. */
    static const int END = -1;

    // -- input ---------------------------------------------------------------

    /**
     * Get the next chunk.  If a token is being read, save its current part.
     */
    bool
    fill ()
    {
        if (m_eof)
        {
            return false;
        }
        if (m_inToken)
        {
            m_scratch.append (m_tokenBegin, static_cast<std::size_t> (m_pos - m_tokenBegin));
        }
        m_chunkOffset += static_cast<std::uint64_t> (m_end - m_begin);
        m_begin = m_pos = m_end = m_tokenBegin = nullptr;

        const char_type* begin = nullptr;
        const char_type* end = nullptr;
        do
        {
            if (!m_source.read (begin, end))
            {
                m_eof = true;
                return false;
            }
        }
        while (begin == end);
        m_begin = m_pos = m_tokenBegin = begin;
        m_end = end;
        return true;
    }

    int
    peek ()
    {
        if (m_pos == m_end && !fill ())
        {
            return END;
        }
        return static_cast<unsigned_type> (*m_pos);
    }

    int
    get ()
    {
        const int ch = peek ();
        if (ch != END)
        {
            ++m_pos;
        }
        return ch;
    }

    std::uint64_t
    getOffset () const
    {
        return m_chunkOffset + static_cast<std::uint64_t> (m_pos - m_begin);
    }

    Location
    makeLocation (std::uint64_t offset) const
    {
        return Location { m_line, offset - m_lineOffset + 1, offset };
    }

    void
    newLine ()
    {
        ++m_line;
        m_lineOffset = getOffset ();
    }

    // -- errors --------------------------------------------------------------

    JsonException
    stateError (const char* function) const
    {
        char msg[96];
        std::snprintf (msg, sizeof (msg), "%s cannot be called at the event %s", function, getEventName (m_event));
        return JsonException (JsonError::STATE, msg, m_location);
    }

    void
    expectNumber (const char* function) const
    {
        if (m_event != Event::VALUE_NUMBER)
        {
            throw stateError (function);
        }
    }

    /**
     * Create the exception for a character that was just returned by get ().
     */
    JsonException
    unexpected (int ch) const
    {
        if (ch == END)
        {
            return JsonException (JsonError::UNEXPECTED_EOF, "unexpected end of input", makeLocation (getOffset ()));
        }
        char msg[48];
        if (ch > ' ' && ch < 0x7f)
        {
            std::snprintf (msg, sizeof (msg), "unexpected character '%c'", ch);
        }
        else if (sizeof (char_type) == 1)
        {
            std::snprintf (msg, sizeof (msg), "unexpected byte 0x%02x", static_cast<unsigned int> (ch));
        }
        else
        {
            std::snprintf (msg, sizeof (msg), "unexpected code unit 0x%04x", static_cast<unsigned int> (ch));
        }
        return syntaxError (msg);
    }

    JsonException
    syntaxError (const char* msg) const
    {
        return JsonException (JsonError::SYNTAX, msg, makeLocation (getOffset () - 1));
    }

    // -- white space ---------------------------------------------------------

    void
    skipByteOrderMark ()
    {
        if (readByteOrderMark (CharSize ()))
        {
            m_lineOffset = getOffset ();
        }
    }

    bool
    readByteOrderMark (Utf16)
    {
        if (peek () != 0xfeff)
        {
            return false;
        }
        ++m_pos;
        return true;
    }

    bool
    readByteOrderMark (Utf8)
    {
        if (peek () != 0xef)
        {
            return false;
        }
        static const int rest[] = { 0xbb, 0xbf };
        ++m_pos;
        for (int expected : rest)
        {
            const int ch = get ();
            if (ch != expected)
            {
                throw unexpected (ch);
            }
        }
        return true;
    }

    /**
     * Get the next character that is not white space or in a comment.
     */
    int
    nextNonSpace ()
    {
        for (;;)
        {
            const int ch = get ();
            switch (ch)
            {
                case ' ':
                case '\t':
                case '\r':
                    break;
                case '\n':
                    newLine ();
                    break;
                case '/':
                    if (!m_allowComments)
                    {
                        return ch;
                    }
                    skipComment ();
                    break;
                default:
                    return ch;
            }
        }
    }

    void
    skipComment ()
    {
        int ch = get ();
        if (ch == '/')
        {
            do
            {
                ch = get ();
            }
            while (ch != '\n' && ch != END);
            if (ch == '\n')
            {
                newLine ();
            }
            return;
        }
        if (ch != '*')
        {
            throw unexpected (ch);
        }
        for (;;)
        {
            ch = get ();
            if (ch == '\n')
            {
                newLine ();
            }
            else if (ch == '*' && peek () == '/')
            {
                ++m_pos;
                return;
            }
            else if (ch == END)
            {
                throw unexpected (ch);
            }
        }
    }

    // -- structure -----------------------------------------------------------

    Event
    readEvent (State state, int ch)
    {
        switch (state)
        {
            case State::FIRST_KEY:
                return ch == '}' ? endStructure (Event::END_OBJECT) : readKey (ch);

            case State::AFTER_KEY:
                if (ch != ':')
                {
                    throw unexpected (ch);
                }
                return readValue (nextNonSpace ());

            case State::FIRST_ELEMENT:
                return ch == ']' ? endStructure (Event::END_ARRAY) : readValue (ch);

            case State::AFTER_VALUE:
            {
                const bool inObject = m_stack.back () == '{';
                if (ch == ',')
                {
                    ch = nextNonSpace ();
                    return inObject ? readKey (ch) : readValue (ch);
                }
                if (ch != (inObject ? '}' : ']'))
                {
                    throw unexpected (ch);
                }
                return endStructure (inObject ? Event::END_OBJECT : Event::END_ARRAY);
            }

            default:
                return readValue (ch);
        }
    }

    /** Record that the current event starts at the last character. */
    void
    startEvent ()
    {
        m_location = makeLocation (getOffset () - 1);
    }

    /** Set the state after a complete value. */
    void
    endValue ()
    {
        m_state = m_stack.empty () ? State::DONE : State::AFTER_VALUE;
    }

    Event
    endStructure (Event event)
    {
        startEvent ();
        m_stack.pop_back ();
        endValue ();
        return event;
    }

    Event
    readKey (int ch)
    {
        if (ch != '"')
        {
            throw unexpected (ch);
        }
        startEvent ();
        readString ();
        m_state = State::AFTER_KEY;
        return Event::KEY_NAME;
    }

    Event
    readValue (int ch)
    {
        if (ch == END)
        {
            throw unexpected (ch);
        }
        startEvent ();

        Event event;
        switch (ch)
        {
            case '{':
                m_stack.push_back ('{');
                m_state = State::FIRST_KEY;
                return Event::START_OBJECT;
            case '[':
                m_stack.push_back ('[');
                m_state = State::FIRST_ELEMENT;
                return Event::START_ARRAY;
            case '"':
                readString ();
                event = Event::VALUE_STRING;
                break;
            case 't':
                readLiteral ("rue");
                event = Event::VALUE_TRUE;
                break;
            case 'f':
                readLiteral ("alse");
                event = Event::VALUE_FALSE;
                break;
            case 'n':
                readLiteral ("ull");
                event = Event::VALUE_NULL;
                break;
            default:
                if (ch != '-' && !isDigit (ch))
                {
                    throw unexpected (ch);
                }
                readNumber (ch);
                event = Event::VALUE_NUMBER;
                break;
        }
        endValue ();
        return event;
    }

    // -- tokens --------------------------------------------------------------

    static bool isDigit (int ch) { return ch >= '0' && ch <= '9'; }

    /** Start a token at the given position of the current chunk. */
    void
    startToken (const char_type* begin)
    {
        m_tokenBegin = begin;
        m_inToken = true;
    }

    /** End the token before the current position. */
    void
    endToken ()
    {
        const std::size_t size = static_cast<std::size_t> (m_pos - m_tokenBegin);
        m_inToken = false;
        if (m_scratch.empty ())
        {
            m_text = string_ref_type (m_tokenBegin, size);
        }
        else
        {
            m_scratch.append (m_tokenBegin, size);
            m_text = string_ref_type (m_scratch.data (), m_scratch.size ());
        }
    }

    void
    readLiteral (const char* rest)
    {
        for (; *rest != '\0'; ++rest)
        {
            const int ch = get ();
            if (ch != *rest)
            {
                throw unexpected (ch);
            }
        }
    }

    /** Skip one or more digits. */
    void
    readDigits ()
    {
        const int ch = get ();
        if (!isDigit (ch))
        {
            throw unexpected (ch);
        }
        while (isDigit (peek ()))
        {
            ++m_pos;
        }
    }

    void
    readNumber (int ch)
    {
        startToken (m_pos - 1);
        m_integral = true;

        if (ch == '-')
        {
            ch = get ();
            if (!isDigit (ch))
            {
                throw unexpected (ch);
            }
        }
        if (ch != '0')
        {
            while (isDigit (peek ()))
            {
                ++m_pos;
            }
        }
        if (peek () == '.')
        {
            m_integral = false;
            ++m_pos;
            readDigits ();
        }
        ch = peek ();
        if (ch == 'e' || ch == 'E')
        {
            m_integral = false;
            ++m_pos;
            ch = peek ();
            if (ch == '+' || ch == '-')
            {
                ++m_pos;
            }
            readDigits ();
        }
        endToken ();
    }

    void
    readString ()
    {
        startToken (m_pos);
        for (;;)
        {
            const char_type* pos = m_pos;
            const char_type* const end = m_end;
            while (pos != end && *pos != '"' && *pos != '\\' && static_cast<unsigned_type> (*pos) >= 0x20)
            {
                ++pos;
            }
            m_pos = pos;

            if (pos == end)
            {
                if (!fill ())
                {
                    throw unexpected (END);
                }
            }
            else if (*pos == '"')
            {
                endToken ();
                ++m_pos;
                return;
            }
            else if (*pos == '\\')
            {
                m_scratch.append (m_tokenBegin, static_cast<std::size_t> (pos - m_tokenBegin));
                m_inToken = false;
                ++m_pos;
                readEscape ();
                startToken (m_pos);
            }
            else
            {
                throw unexpected (get ());
            }
        }
    }

    void
    readEscape ()
    {
        const int ch = get ();
        switch (ch)
        {
            case '"':
            case '\\':
            case '/':
                m_scratch.push_back (static_cast<char_type> (ch));
                break;
            case 'b':
                m_scratch.push_back (static_cast<char_type> ('\b'));
                break;
            case 'f':
                m_scratch.push_back (static_cast<char_type> ('\f'));
                break;
            case 'n':
                m_scratch.push_back (static_cast<char_type> ('\n'));
                break;
            case 'r':
                m_scratch.push_back (static_cast<char_type> ('\r'));
                break;
            case 't':
                m_scratch.push_back (static_cast<char_type> ('\t'));
                break;
            case 'u':
                readUnicodeEscape ();
                break;
            default:
                throw unexpected (ch);
        }
    }

    std::uint32_t
    readHex4 ()
    {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
        {
            const int ch = get ();
            int digit;
            if (isDigit (ch))
            {
                digit = ch - '0';
            }
            else if (ch >= 'a' && ch <= 'f')
            {
                digit = ch - 'a' + 10;
            }
            else if (ch >= 'A' && ch <= 'F')
            {
                digit = ch - 'A' + 10;
            }
            else
            {
                throw unexpected (ch);
            }
            value = (value << 4) | static_cast<std::uint32_t> (digit);
        }
        return value;
    }

    /**
     * Read the escape sequence after \\u, and the second half of a surrogate
     * pair.  Unpaired surrogates are not characters and are rejected.
     */
    void
    readUnicodeEscape ()
    {
        std::uint32_t code = readHex4 ();
        if (code >= 0xd800 && code <= 0xdfff)
        {
            if (code >= 0xdc00 || peek () != '\\')
            {
                throw syntaxError ("unpaired surrogate in a \\u escape sequence");
            }
            ++m_pos;
            if (peek () != 'u')
            {
                throw syntaxError ("unpaired surrogate in a \\u escape sequence");
            }
            ++m_pos;
            const std::uint32_t low = readHex4 ();
            if (low < 0xdc00 || low > 0xdfff)
            {
                throw syntaxError ("unpaired surrogate in a \\u escape sequence");
            }
            code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
        }
        pushCodePoint (code, CharSize ());
    }

    void
    pushCodePoint (std::uint32_t code, Utf16)
    {
        if (code < 0x10000)
        {
            m_scratch.push_back (static_cast<char_type> (code));
        }
        else
        {
            m_scratch.push_back (static_cast<char_type> (0xd800 + ((code - 0x10000) >> 10)));
            m_scratch.push_back (static_cast<char_type> (0xdc00 + ((code - 0x10000) & 0x3ff)));
        }
    }

    void
    pushCodePoint (std::uint32_t code, Utf8)
    {
        if (code < 0x80)
        {
            pushByte (code);
        }
        else if (code < 0x800)
        {
            pushByte (0xc0 | (code >> 6));
            pushByte (0x80 | (code & 0x3f));
        }
        else if (code < 0x10000)
        {
            pushByte (0xe0 | (code >> 12));
            pushByte (0x80 | ((code >> 6) & 0x3f));
            pushByte (0x80 | (code & 0x3f));
        }
        else
        {
            pushByte (0xf0 | (code >> 18));
            pushByte (0x80 | ((code >> 12) & 0x3f));
            pushByte (0x80 | ((code >> 6) & 0x3f));
            pushByte (0x80 | (code & 0x3f));
        }
    }

    void
    pushByte (std::uint32_t byte)
    {
        m_scratch.push_back (static_cast<char_type> (static_cast<unsigned char> (byte)));
    }

    /**
     * Convert numbers that have an exact result with a single floating point
     * operation: at most 15 digits, and a power of ten up to 22.
     */
    bool
    getSimpleDouble (double& value) const
    {
#if defined (FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0
        static const double powers[] =
        {
            1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
            1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
        };

        if (m_text.size () > 17)    // 15 digits, a sign and a decimal point
        {
            return false;
        }
        const char_type* p = m_text.begin ();
        const bool negative = *p == '-';
        if (negative)
        {
            ++p;
        }
        std::int64_t digits = 0;
        int count = 0;
        int scale = 0;
        bool fraction = false;
        for (; p != m_text.end (); ++p)
        {
            if (*p == '.')
            {
                fraction = true;
                continue;
            }
            if (!isDigit (*p))
            {
                return false;       // leave exponents to strtod ()
            }
            digits = digits * 10 + (*p - '0');
            ++count;
            scale += fraction ? 1 : 0;
        }
        if (count > 15)
        {
            return false;
        }
        value = static_cast<double> (digits) / powers[scale];
        if (negative)
        {
            value = -value;
        }
        return true;
#else
        (void) value;
        return false;
#endif
    }

    Source&             m_source;
    String<char_type>   m_scratch;  // tokens that cannot stay in the chunk
    String<char>        m_stack;    // a '{' or '[' for each open structure

    const char_type*    m_begin;    // the current chunk
    const char_type*    m_pos;
    const char_type*    m_end;
    std::uint64_t   m_chunkOffset;  // input offset of the current chunk
    std::uint64_t   m_line;
    std::uint64_t   m_lineOffset;   // input offset of the current line

    const char_type*    m_tokenBegin;   // the part of the token not in m_scratch
    bool            m_inToken;
    bool            m_eof;
    bool            m_integral;
    bool            m_allowComments;

    State           m_state;
    Event           m_event;
    Location        m_location;
    string_ref_type m_text;
};

}   // namespace cookjson

#endif  // COOKJSON_PARSER_H
