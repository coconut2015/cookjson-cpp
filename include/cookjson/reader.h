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
#ifndef COOKJSON_READER_H
#define COOKJSON_READER_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>

#include "buffer.h"
#include "encoding.h"
#include "event.h"
#include "exception.h"
#include "number.h"
#include "scan.h"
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
    /**
     * The character type.
     *
     * @since   1.0
     */
    typedef decltype (test<Source> (nullptr)) type;
};

/**
 * A pull parser for UTF-8 or UTF-16 JSON text.
 *
 *     while (reader.hasNext ())
 *     {
 *         switch (reader.next ())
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
 * Utf16MemorySource or Utf16FileSource, both the input and the strings are
 * UTF-16.  Nothing is converted between the encodings.
 *
 * The reader checks the JSON syntax.  It only checks if the characters in
 * strings are valid UTF-8 or UTF-16 after setValidateEncoding (true).
 *
 * @tparam  Source
 *          the input, such as MemorySource.  See source.h.
 * @tparam  Allocator
 *          a standard allocator for any type.  It is rebound as needed.
 * @since   1.0
 */
template<class Source, class Allocator = std::allocator<char> >
class JsonReader
{
public:
    /**
     * The type of the source.
     *
     * @since   1.0
     */
    typedef Source  source_type;

    /**
     * The type of the allocator.
     *
     * @since   1.0
     */
    typedef Allocator   allocator_type;

    /**
     * The character type: char for UTF-8, or char16_t for UTF-16.
     *
     * @since   1.0
     */
    typedef typename SourceChar<Source>::type   char_type;

    /**
     * The type of the strings returned by getString ().
     *
     * @since   1.0
     */
    typedef BasicStringRef<char_type>           string_ref_type;

    static_assert (sizeof (char_type) == 1 || sizeof (char_type) == 2,
                   "the source must be UTF-8 or UTF-16");

    /**
     * Constructor.
     *
     * @param   source
     *          the input, which must outlive this reader.
     * @param   allocator
     *          the allocator to copy.
     * @since   1.0
     */
    explicit JsonReader (Source& source, const Allocator& allocator = Allocator ())
    : m_source (source),
      m_scratch (RebindAllocator<char_type> (allocator)),
      m_outerLevels (RebindAllocator<std::uint64_t> (allocator)),
      m_levels (0),
      m_depth (0),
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
      m_allowTrailingCommas (false),
      m_allowNanAndInfinity (false),
      m_allowEscapedApostrophe (false),
      m_validateEncoding (false),
      m_state (State::ROOT),
      m_event (Event::NONE),
      m_eventLine (1),
      m_eventLineOffset (0),
      m_eventOffset (0)
    {
    }

    JsonReader (const JsonReader&) = delete;
    JsonReader& operator= (const JsonReader&) = delete;

    /**
     * Check if line and block comments are allowed.
     *
     * @return  whether comments are allowed.
     * @since   1.0
     */
    bool isAllowComments () const { return m_allowComments; }

    /**
     * Set whether line and block comments are allowed.  The default is false,
     * since they are not part of JSON.
     *
     * @param   allowComments
     *          whether to allow comments.
     * @since   1.0
     */
    void setAllowComments (bool allowComments) { m_allowComments = allowComments; }

    /**
     * Check if a comma is allowed after the last member or element.
     *
     * @return  whether trailing commas are allowed.
     * @since   1.0
     */
    bool isAllowTrailingCommas () const { return m_allowTrailingCommas; }

    /**
     * Set whether a comma is allowed after the last member of an object or
     * the last element of an array, as in [ 1, 2, ].  The default is false,
     * since it is not part of JSON.  A comma alone, as in [ , ], is still an
     * error.
     *
     * @param   allowTrailingCommas
     *          whether to allow trailing commas.
     * @since   1.0
     */
    void setAllowTrailingCommas (bool allowTrailingCommas) { m_allowTrailingCommas = allowTrailingCommas; }

    /**
     * Check if NaN, Infinity and -Infinity are allowed as numbers.
     *
     * @return  whether they are allowed.
     * @since   1.0
     */
    bool isAllowNanAndInfinity () const { return m_allowNanAndInfinity; }

    /**
     * Set whether NaN, Infinity and -Infinity are allowed as numbers.  The
     * default is false, since they are not part of JSON.
     *
     * They are VALUE_NUMBER events.  getString () returns the text as it is,
     * getDouble () returns the value, and isIntegralNumber () is false.
     *
     * @param   allowNanAndInfinity
     *          whether to allow them.
     * @since   1.0
     */
    void setAllowNanAndInfinity (bool allowNanAndInfinity) { m_allowNanAndInfinity = allowNanAndInfinity; }

    /**
     * Check if the escape sequence \' is allowed in strings.
     *
     * @return  whether it is allowed.
     * @since   1.0
     */
    bool isAllowEscapedApostrophe () const { return m_allowEscapedApostrophe; }

    /**
     * Set whether the escape sequence \' is allowed in strings, for an
     * apostrophe.  The default is false, since it is not part of JSON.
     *
     * @param   allowEscapedApostrophe
     *          whether to allow it.
     * @since   1.0
     */
    void setAllowEscapedApostrophe (bool allowEscapedApostrophe) { m_allowEscapedApostrophe = allowEscapedApostrophe; }

    /**
     * Check if the encoding of strings is validated.
     *
     * @return  whether it is validated.
     * @since   1.0
     */
    bool isValidateEncoding () const { return m_validateEncoding; }

    /**
     * Set whether to check that keys and strings are valid UTF-8 or UTF-16.
     * The default is false, since it takes time.
     *
     * If one is not, next () throws an exception with JsonError::SYNTAX and the
     * position where the string starts.  Comments are not checked.
     *
     * @param   validateEncoding
     *          whether to check the encoding.
     * @since   1.0
     */
    void setValidateEncoding (bool validateEncoding) { m_validateEncoding = validateEncoding; }

    /**
     * Check if there are more events.
     *
     * @return  false if the root value is complete, or if next () has failed.
     * @since   1.0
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
     *          if the input is not valid.  The reader cannot continue.
     * @since   1.0
     */
    Event
    next ()
    {
        if (!hasNext ())
        {
            throwError (JsonError::STATE, "next () called without a next event", getLocation ());
        }

        const State state = m_state;
        // These stay in place if an exception is thrown.
        m_state = State::FAILED;
        m_event = Event::NONE;
        m_scratch.clear ();

        if (state == State::ROOT)
        {
            skipByteOrderMark ();
        }
        m_event = readEvent (state);
        return m_event;
    }

    /**
     * Skip a value, with everything in it.
     *
     * At the start of an object or array, this moves to its end.  At any other
     * value, it does nothing.  Before the first event and at a key, it skips
     * the value that follows.  Call next () afterwards, as after reading a
     * value.
     *
     * The value is still checked.
     *
     * @throws  JsonException
     *          if the input is not valid, or with JsonError::STATE at the end
     *          of an object or array, since no value starts there.
     * @since   1.0
     */
    void
    skipValue ()
    {
        Event event = m_event;
        if (event == Event::NONE || event == Event::KEY_NAME)
        {
            event = next ();
        }
        if (event == Event::END_OBJECT || event == Event::END_ARRAY)
        {
            throwStateError ("skipValue ()");
        }
        if (event == Event::START_OBJECT || event == Event::START_ARRAY)
        {
            skipLevel ();
        }
    }

    /**
     * Skip the rest of the object that the reader is in, and move to its end.
     *
     * This does nothing if the reader is not in an object.  In an array inside
     * of an object, it is in the array.  To skip only one value, such as that of
     * a key, use skipValue ().
     *
     * @throws  JsonException
     *          if the input is not valid.
     * @since   1.0
     */
    void
    skipObject ()
    {
        if (m_depth != 0 && isInObject ())
        {
            skipLevel ();
        }
    }

    /**
     * Skip the rest of the array that the reader is in, and move to its end.
     *
     * This does nothing if the reader is not in an array.  In an object inside
     * of an array, it is in the object.
     *
     * @throws  JsonException
     *          if the input is not valid.
     * @since   1.0
     */
    void
    skipArray ()
    {
        if (m_depth != 0 && !isInObject ())
        {
            skipLevel ();
        }
    }

    /**
     * Check that only white space (and comments, if they are allowed) follows
     * the root value.  This reads the source to its end.
     *
     * The root value must be used before this, since there is no current event
     * afterwards.
     *
     * @throws  JsonException
     *          if there is anything else, or if the root value is not
     *          complete.
     * @since   1.0
     */
    void
    finish ()
    {
        if (m_state != State::DONE)
        {
            throwStateError ("finish ()");
        }
        // These stay in place if an exception is thrown.  The text of the event
        // can be in the chunk that is replaced.
        m_state = State::FAILED;
        m_event = Event::NONE;
        const int ch = nextNonSpace ();
        if (ch != END)
        {
            throwUnexpected (ch);
        }
        m_state = State::DONE;
    }

    /**
     * Get the allocator.
     *
     * @return  a copy of the allocator.
     * @since   1.0
     */
    Allocator getAllocator () const { return Allocator (m_scratch.getAllocator ()); }

    /**
     * Get the current event.
     *
     * @return  the current event, or Event::NONE before the first one, after
     *          finish () and after an error of the input.
     * @since   1.0
     */
    Event getEvent () const { return m_event; }

    /**
     * Get the location of the current event.
     *
     * @return  where the current event starts.
     * @since   1.0
     */
    Location
    getLocation () const
    {
        return Location { m_eventLine, m_eventOffset - m_eventLineOffset + 1, m_eventOffset };
    }

    /**
     * Get the depth of the current event.
     *
     * @return  the number of objects and arrays that are open.
     * @since   1.0
     */
    std::size_t getDepth () const { return m_depth; }

    /**
     * Get the text of the current KEY_NAME, VALUE_STRING or VALUE_NUMBER.
     *
     * @return  the text, which is valid until next () or finish () is called
     *          or the reader is destroyed.
     * @throws  JsonException
     *          with JsonError::STATE if the current event is not one of these.
     * @since   1.0
     */
    string_ref_type
    getString () const
    {
        if (m_event != Event::KEY_NAME &&
            m_event != Event::VALUE_STRING &&
            m_event != Event::VALUE_NUMBER)
        {
            throwStateError ("getString ()");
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
     * @throws  JsonException
     *          with JsonError::STATE if the current event is not one of these.
     * @since   1.0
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
     * @throws  JsonException
     *          with JsonError::STATE if the current event is not VALUE_NUMBER.
     * @since   1.0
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
     * This does not truncate.
     *
     * @tparam  Int
     *          the integer type.
     * @return  the number.
     * @throws  JsonException
     *          if the number does not fit in the type, or if
     *          isIntegralNumber () is false.
     * @since   1.0
     */
    template<class Int = std::int64_t>
    Int
    getInt () const
    {
        static_assert (std::is_integral<Int>::value && !std::is_same<Int, bool>::value,
                       "getInt () requires an integer type");
        static_assert (sizeof (Int) <= sizeof (std::uintmax_t), "the integer type is too large");

        expectNumber ("getInt ()");
        if (!m_integral)
        {
            throwError (JsonError::RANGE, "the number is not an integer", getLocation ());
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
        if (m_text.end () - p <= std::numeric_limits<std::uintmax_t>::digits10)
        {
            // This cannot overflow.
            for (; p != m_text.end (); ++p)
            {
                value = value * 10 + static_cast<std::uintmax_t> (*p - '0');
            }
            if (value > limit)
            {
                throwError (JsonError::RANGE, "the number is out of range", getLocation ());
            }
        }
        for (; p != m_text.end (); ++p)
        {
            const std::uintmax_t digit = static_cast<std::uintmax_t> (*p - '0');
            if (value > limit / 10 || digit > limit - value * 10)
            {
                throwError (JsonError::RANGE, "the number is out of range", getLocation ());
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
     * @return  the closest double.  Numbers that are too large give infinity.
     * @throws  JsonException
     *          with JsonError::STATE if the current event is not VALUE_NUMBER.
     * @since   1.0
     */
    double
    getDouble () const
    {
        expectNumber ("getDouble ()");

        double value;
        if (!isDigit (static_cast<unsigned_type> (m_text.end ()[-1])))
        {
            return getSpecialDouble ();
        }
        if (DoubleConverter::convert (m_text.begin (), m_text.end (), value))
        {
            return value;
        }

        return convertSlowly ();
    }

private:
    typedef typename std::make_unsigned<char_type>::type    unsigned_type;
    /** The size of a character, to select the functions for an encoding. */
    typedef std::integral_constant<std::size_t, sizeof (char_type)> CharSize;
    typedef std::integral_constant<std::size_t, 1>          Utf8;
    typedef std::integral_constant<std::size_t, 2>          Utf16;

    template<class T>
    using RebindAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<T>;

    /** @return  the value of NaN, Infinity or -Infinity. */
    COOKJSON_NOINLINE double
    getSpecialDouble () const
    {
        if (m_text.begin ()[0] == 'N')
        {
            return std::numeric_limits<double>::quiet_NaN ();
        }
        const double infinity = std::numeric_limits<double>::infinity ();
        return m_text.begin ()[0] == '-' ? -infinity : infinity;
    }

    /** This is not inlined, since it is rare. */
    COOKJSON_NOINLINE double
    convertSlowly () const
    {
        return DoubleConverter::convertSlowly (m_text.begin (), m_text.end ());
    }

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
    COOKJSON_NOINLINE bool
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

    // These are not inlined, since an exception makes the stack frame of the
    // function that creates it large.

    [[noreturn]] COOKJSON_NOINLINE static void
    throwError (JsonError error, const char* msg, const Location& location)
    {
        throw JsonException (error, msg, location);
    }

    [[noreturn]] COOKJSON_NOINLINE void
    throwStateError (const char* function) const
    {
        char msg[96];
        std::snprintf (msg, sizeof (msg), "%s cannot be called at the event %s", function, getEventName (m_event));
        throwError (JsonError::STATE, msg, getLocation ());
    }

    void
    expectNumber (const char* function) const
    {
        if (m_event != Event::VALUE_NUMBER)
        {
            throwStateError (function);
        }
    }

    /**
     * Throw the exception for a character that was just returned by get ().
     */
    [[noreturn]] COOKJSON_NOINLINE void
    throwUnexpected (int ch) const
    {
        if (ch == END)
        {
            throwError (JsonError::UNEXPECTED_EOF, "unexpected end of input", makeLocation (getOffset ()));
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
        throwSyntaxError (msg);
    }

    /**
     * Throw the exception for the last character that was read.
     */
    [[noreturn]] COOKJSON_NOINLINE void
    throwSyntaxError (const char* msg) const
    {
        throwError (JsonError::SYNTAX, msg, makeLocation (getOffset () - 1));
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
                throwUnexpected (ch);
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
        if (m_pos != m_end)
        {
            const unsigned_type ch = static_cast<unsigned_type> (*m_pos);
            if (ch > ' ' && ch != '/')
            {
                ++m_pos;
                return ch;
            }
        }
        return skipSpace ();
    }

    COOKJSON_NOINLINE int
    skipSpace ()
    {
        do
        {
            const char_type* pos = m_pos;
            const char_type* end = m_end;
            while (pos != end)
            {
                const unsigned_type ch = static_cast<unsigned_type> (*pos);
                ++pos;
                if (ch == '\n')
                {
                    ++m_line;
                    m_lineOffset = m_chunkOffset + static_cast<std::uint64_t> (pos - m_begin);
                    pos = skipIndentation (pos, end);
                }
                else if (ch == '/' && m_allowComments)
                {
                    m_pos = pos;
                    skipComment ();
                    pos = m_pos;
                    end = m_end;
                }
                else if (ch != ' ' && ch != '\t' && ch != '\r')
                {
                    m_pos = pos;
                    return ch;
                }
            }
            m_pos = pos;
        }
        while (fill ());
        return END;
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
            throwUnexpected (ch);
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
                throwUnexpected (ch);
            }
        }
    }

    // -- structure -----------------------------------------------------------

    COOKJSON_INLINE Event
    readEvent (State state)
    {
        int ch = nextNonSpace ();
        switch (state)
        {
            case State::FIRST_KEY:
                return ch == '}' ? endStructure (Event::END_OBJECT) : readKey (ch);

            case State::AFTER_KEY:
                if (ch != ':')
                {
                    throwUnexpected (ch);
                }
                ch = nextNonSpace ();
                break;

            case State::FIRST_ELEMENT:
                if (ch == ']')
                {
                    return endStructure (Event::END_ARRAY);
                }
                break;

            case State::AFTER_VALUE:
            {
                const bool inObject = isInObject ();
                if (ch != ',')
                {
                    if (ch != (inObject ? '}' : ']'))
                    {
                        throwUnexpected (ch);
                    }
                    return endStructure (inObject ? Event::END_OBJECT : Event::END_ARRAY);
                }
                ch = nextNonSpace ();
                if (inObject)
                {
                    return ch == '"' ? readKey (ch) : readKeyAfterComma (ch);
                }
                if (ch == ']' && m_allowTrailingCommas)
                {
                    return endStructure (Event::END_ARRAY);
                }
                break;
            }

            default:
                break;
        }
        return readValue (ch);
    }

    /** Record that the current event starts at the last character. */
    void
    startEvent ()
    {
        m_eventLine = m_line;
        m_eventLineOffset = m_lineOffset;
        m_eventOffset = getOffset () - 1;
    }

    /** @return  whether the innermost level is an object, if there is one. */
    bool isInObject () const { return (m_levels & 1) != 0; }

    /** Move to the end of the innermost object or array. */
    void
    skipLevel ()
    {
        // The depth includes it until its end event.
        const std::size_t depth = m_depth;
        while (m_depth >= depth)
        {
            next ();
        }
    }

    /** Enter an object or array. */
    void
    pushLevel (bool isObject)
    {
        if (m_depth % 64 == 0 && m_depth != 0)
        {
            m_outerLevels.push (m_levels);
        }
        m_levels = (m_levels << 1) | (isObject ? 1 : 0);
        ++m_depth;
    }

    /** Leave an object or array. */
    void
    popLevel ()
    {
        --m_depth;
        m_levels >>= 1;
        if (m_depth % 64 == 0 && m_depth != 0)
        {
            m_levels = m_outerLevels.back ();
            m_outerLevels.pop ();
        }
    }

    /** Set the state after a complete value. */
    void
    endValue ()
    {
        m_state = m_depth == 0 ? State::DONE : State::AFTER_VALUE;
    }

    Event
    endStructure (Event event)
    {
        startEvent ();
        popLevel ();
        endValue ();
        return event;
    }

    Event
    readKey (int ch)
    {
        if (ch != '"')
        {
            throwUnexpected (ch);
        }
        startEvent ();
        readString ();
        m_state = State::AFTER_KEY;
        return Event::KEY_NAME;
    }

    /** Read the end of an object after a trailing comma, or find the error. */
    COOKJSON_NOINLINE Event
    readKeyAfterComma (int ch)
    {
        if (ch != '}' || !m_allowTrailingCommas)
        {
            throwUnexpected (ch);
        }
        return endStructure (Event::END_OBJECT);
    }

    COOKJSON_INLINE Event
    readValue (int ch)
    {
        if (ch == END)
        {
            throwUnexpected (ch);
        }
        startEvent ();

        // The most likely values are first.  MSVC is much slower with a switch.
        Event event;
        if (ch == '"')
        {
            readString ();
            event = Event::VALUE_STRING;
        }
        else if (ch == '{')
        {
            pushLevel (true);
            m_state = State::FIRST_KEY;
            return Event::START_OBJECT;
        }
        else if (ch == '[')
        {
            pushLevel (false);
            m_state = State::FIRST_ELEMENT;
            return Event::START_ARRAY;
        }
        else if (isDigit (ch) || ch == '-')
        {
            readNumber (ch);
            event = Event::VALUE_NUMBER;
        }
        else if (ch == 't' || ch == 'f' || ch == 'n')
        {
            event = readLiteral (ch);
        }
        else
        {
            readOtherValue (ch);
            event = Event::VALUE_NUMBER;
        }
        endValue ();
        return event;
    }

    /** Read NaN or Infinity, or find the error. */
    COOKJSON_NOINLINE void
    readOtherValue (int ch)
    {
        if (!m_allowNanAndInfinity || (ch != 'N' && ch != 'I'))
        {
            throwUnexpected (ch);
        }
        startToken (m_pos - 1);
        readSpecialNumber (ch);
    }

    /** Read the rest of NaN or Infinity, after its first character. */
    void
    readSpecialNumber (int ch)
    {
        readSplitLiteral (ch == 'N' ? "aN" : "nfinity");
        endToken ();
        m_integral = false;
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

    /**
     * Read true, false or null.  Which one it is is often random, so this does
     * not branch on it.
     */
    Event
    readLiteral (int first)
    {
        static const char_type words[3][4] =
        {
            { 't', 'r', 'u', 'e' }, { 'f', 'a', 'l', 's' }, { 'n', 'u', 'l', 'l' }
        };
        static const Event events[3] = { Event::VALUE_TRUE, Event::VALUE_FALSE, Event::VALUE_NULL };
        const int isFalse = first == 'f';
        const int index = isFalse + 2 * (first == 'n');
        // false has one more character, which is checked too.
        if (m_end - m_pos >= 4)
        {
            // A memcmp () of a fixed size is a single comparison, and & does
            // not branch.
            const bool same = (std::memcmp (m_pos - 1, words[index], sizeof (words[index])) == 0)
                              & ((isFalse == 0) | (m_pos[3] == 'e'));
            if (same)
            {
                m_pos += 3 + isFalse;
                return events[index];
            }
        }
        readSplitLiteral (first == 't' ? "rue" : first == 'f' ? "alse" : "ull");
        return events[index];
    }

    template<std::size_t SIZE>
    void
    readLiteral (const char (&rest)[SIZE])
    {
        if (static_cast<std::size_t> (m_end - m_pos) >= SIZE - 1)
        {
            bool same = true;
            for (std::size_t i = 0; i < SIZE - 1; ++i)
            {
                same &= m_pos[i] == static_cast<char_type> (rest[i]);
            }
            if (same)
            {
                m_pos += SIZE - 1;
                return;
            }
        }
        readSplitLiteral (rest);
    }

    /** Read a literal that is not in a single chunk, or find its error. */
    COOKJSON_NOINLINE void
    readSplitLiteral (const char* rest)
    {
        for (; *rest != '\0'; ++rest)
        {
            const int ch = get ();
            if (ch != *rest)
            {
                throwUnexpected (ch);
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
            throwUnexpected (ch);
        }
        while (isDigit (peek ()))
        {
            ++m_pos;
        }
    }

    /** Skip digits. */
    static const char_type*
    skipDigits (const char_type* pos, const char_type* end)
    {
        while (pos != end && isDigit (static_cast<unsigned_type> (*pos)))
        {
            ++pos;
        }
        return pos;
    }

    void
    readNumber (int ch)
    {
        // Most numbers are valid, and end before the chunk does.
        const char_type* const end = m_end;
        const char_type* pos = m_pos;
        bool integral = true;
        bool valid = true;
        if (ch == '-')
        {
            ch = pos != end ? static_cast<unsigned_type> (*pos++) : 0;
            valid = isDigit (ch);
        }
        if (ch != '0')
        {
            pos = skipDigits (pos, end);
        }
        if (pos != end && *pos == '.')
        {
            const char_type* const digits = pos + 1;
            pos = skipDigits (digits, end);
            valid &= pos != digits;
            integral = false;
        }
        if (pos != end && (*pos == 'e' || *pos == 'E'))
        {
            ++pos;
            if (pos != end && (*pos == '+' || *pos == '-'))
            {
                ++pos;
            }
            const char_type* const digits = pos;
            pos = skipDigits (digits, end);
            valid &= pos != digits;
            integral = false;
        }
        if (valid && pos != end)
        {
            m_text = string_ref_type (m_pos - 1, static_cast<std::size_t> (pos - m_pos) + 1);
            m_integral = integral;
            m_pos = pos;
            return;
        }
        readSplitNumber (static_cast<unsigned_type> (m_pos[-1]));
    }

    /** Read a number that may continue in the next chunk, or find its error. */
    COOKJSON_NOINLINE void
    readSplitNumber (int ch)
    {
        startToken (m_pos - 1);
        m_integral = true;

        if (ch == '-')
        {
            ch = get ();
            if (!isDigit (ch))
            {
                if (ch != 'I' || !m_allowNanAndInfinity)
                {
                    throwUnexpected (ch);
                }
                readSpecialNumber (ch);
                return;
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
            const char_type* const end = m_end;
            const char_type* const pos = findStringEnd (m_pos, end);
            m_pos = pos;

            if (pos == end)
            {
                if (!fill ())
                {
                    throwUnexpected (END);
                }
            }
            else if (*pos == '"')
            {
                endToken ();
                if (m_validateEncoding)
                {
                    checkEncoding ();
                }
                ++m_pos;
                return;
            }
            else if (*pos == '\\')
            {
                m_scratch.append (m_tokenBegin, static_cast<std::size_t> (pos - m_tokenBegin));
                m_inToken = false;
                readEscapes ();
                startToken (m_pos);
            }
            else
            {
                throwUnexpected (get ());
            }
        }
    }

    /** Check the string that was just read. */
    COOKJSON_NOINLINE void
    checkEncoding () const
    {
        if (!isValidText (m_text.begin (), m_text.end ()))
        {
            throwError (JsonError::SYNTAX, sizeof (char_type) == 1 ? "the string is not valid UTF-8"
                                                                   : "the string is not valid UTF-16", getLocation ());
        }
    }

    /** Read one or more escape sequences that follow each other. */
    void
    readEscapes ()
    {
        do
        {
            // The longest sequence is a surrogate pair of 12 characters.
            if (m_end - m_pos < 12 || !readWholeEscape ())
            {
                ++m_pos;
                readEscape ();
            }
        }
        while (m_pos != m_end && *m_pos == '\\');
    }

    /**
     * Read an escape sequence that is in the chunk.
     *
     * @return  false if it is not valid.  Nothing was read then.
     */
    bool
    readWholeEscape ()
    {
        const char_type* const pos = m_pos;
        char ch;
        switch (pos[1])
        {
            case '"':
            case '\\':
            case '/':
                ch = static_cast<char> (pos[1]);
                break;
            case 'b':
                ch = '\b';
                break;
            case 'f':
                ch = '\f';
                break;
            case 'n':
                ch = '\n';
                break;
            case 'r':
                ch = '\r';
                break;
            case 't':
                ch = '\t';
                break;
            case 'u':
            {
                std::int32_t code = getHex4 (pos + 2);
                if (code < 0)
                {
                    return false;
                }
                m_pos = pos + 6;
                if (code >= 0xd800 && code <= 0xdfff)
                {
                    const std::int32_t low = pos[6] == '\\' && pos[7] == 'u' ? getHex4 (pos + 8) : -1;
                    if (code >= 0xdc00 || low < 0xdc00 || low > 0xdfff)
                    {
                        m_pos = pos;
                        return false;
                    }
                    code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                    m_pos = pos + 12;
                }
                pushCodePoint (static_cast<std::uint32_t> (code), CharSize ());
                return true;
            }
            default:
                return false;
        }
        m_scratch.push (static_cast<char_type> (ch));
        m_pos = pos + 2;
        return true;
    }

    /** @return  the value of 4 hexadecimal digits, or a negative number. */
    static std::int32_t
    getHex4 (const char_type* pos)
    {
        const int a = getHexDigit (static_cast<unsigned_type> (pos[0]));
        const int b = getHexDigit (static_cast<unsigned_type> (pos[1]));
        const int c = getHexDigit (static_cast<unsigned_type> (pos[2]));
        const int d = getHexDigit (static_cast<unsigned_type> (pos[3]));
        return (a | b | c | d) < 0 ? -1 : (a << 12) | (b << 8) | (c << 4) | d;
    }

    /** Read an escape sequence after the backslash. */
    COOKJSON_NOINLINE void
    readEscape ()
    {
        const int ch = get ();
        switch (ch)
        {
            case '"':
            case '\\':
            case '/':
                m_scratch.push (static_cast<char_type> (ch));
                break;
            case 'b':
                m_scratch.push (static_cast<char_type> ('\b'));
                break;
            case 'f':
                m_scratch.push (static_cast<char_type> ('\f'));
                break;
            case 'n':
                m_scratch.push (static_cast<char_type> ('\n'));
                break;
            case 'r':
                m_scratch.push (static_cast<char_type> ('\r'));
                break;
            case 't':
                m_scratch.push (static_cast<char_type> ('\t'));
                break;
            case 'u':
                readUnicodeEscape ();
                break;
            case '\'':
                if (!m_allowEscapedApostrophe)
                {
                    throwUnexpected (ch);
                }
                m_scratch.push (static_cast<char_type> (ch));
                break;
            default:
                throwUnexpected (ch);
        }
    }

    /** @return  the value of a hexadecimal digit, or -1 for others. */
    static int
    getHexDigit (unsigned int ch)
    {
        static const signed char values[] =
        {
            0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1, -1, -1, -1, -1, -1,           // 0 to ?
            -1, 10, 11, 12, 13, 14, 15, -1, -1, -1, -1, -1, -1, -1, -1, -1, // @ to O
            -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, // P to _
            -1, 10, 11, 12, 13, 14, 15                                      // ` to f
        };
        const unsigned int index = ch - '0';
        return index < sizeof (values) ? values[index] : -1;
    }

    std::uint32_t
    readHex4 ()
    {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
        {
            const int ch = get ();
            const int digit = getHexDigit (static_cast<unsigned int> (ch));
            if (digit < 0)
            {
                throwUnexpected (ch);
            }
            value = (value << 4) | static_cast<std::uint32_t> (digit);
        }
        return value;
    }

    /** Read a character between the two halves of a surrogate pair. */
    void
    expectSurrogateChar (char expected)
    {
        const int ch = get ();
        if (ch == END)
        {
            throwUnexpected (ch);
        }
        if (ch != expected)
        {
            throwSyntaxError ("unpaired surrogate in a \\u escape sequence");
        }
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
            if (code >= 0xdc00)
            {
                throwSyntaxError ("unpaired surrogate in a \\u escape sequence");
            }
            expectSurrogateChar ('\\');
            expectSurrogateChar ('u');
            const std::uint32_t low = readHex4 ();
            if (low < 0xdc00 || low > 0xdfff)
            {
                throwSyntaxError ("unpaired surrogate in a \\u escape sequence");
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
            m_scratch.push (static_cast<char_type> (code));
        }
        else
        {
            m_scratch.push (static_cast<char_type> (0xd800 + ((code - 0x10000) >> 10)));
            m_scratch.push (static_cast<char_type> (0xdc00 + ((code - 0x10000) & 0x3ff)));
        }
    }

    void
    pushCodePoint (std::uint32_t code, Utf8)
    {
        char_type* const out = m_scratch.prepare (4);
        if (code < 0x80)
        {
            out[0] = toByte (code);
            m_scratch.add (1);
        }
        else if (code < 0x800)
        {
            out[0] = toByte (0xc0 | (code >> 6));
            out[1] = toByte (0x80 | (code & 0x3f));
            m_scratch.add (2);
        }
        else if (code < 0x10000)
        {
            out[0] = toByte (0xe0 | (code >> 12));
            out[1] = toByte (0x80 | ((code >> 6) & 0x3f));
            out[2] = toByte (0x80 | (code & 0x3f));
            m_scratch.add (3);
        }
        else
        {
            out[0] = toByte (0xf0 | (code >> 18));
            out[1] = toByte (0x80 | ((code >> 12) & 0x3f));
            out[2] = toByte (0x80 | ((code >> 6) & 0x3f));
            out[3] = toByte (0x80 | (code & 0x3f));
            m_scratch.add (4);
        }
    }

    static char_type
    toByte (std::uint32_t byte)
    {
        return static_cast<char_type> (static_cast<unsigned char> (byte));
    }

    Source&             m_source;
    /** Tokens that cannot stay in the chunk. */
    Buffer<char_type, RebindAllocator<char_type> >                  m_scratch;

    // A bit for each open structure, which is 1 for objects.  The current one
    // is the lowest bit of m_levels.  Each 64 outer ones are in m_outerLevels.
    Stack<std::uint64_t, RebindAllocator<std::uint64_t> >           m_outerLevels;
    std::uint64_t       m_levels;
    std::size_t         m_depth;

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
    bool            m_allowTrailingCommas;
    bool            m_allowNanAndInfinity;
    bool            m_allowEscapedApostrophe;
    bool            m_validateEncoding;

    State           m_state;
    Event           m_event;

    // Where the current event starts.
    std::uint64_t   m_eventLine;
    std::uint64_t   m_eventLineOffset;
    std::uint64_t   m_eventOffset;

    string_ref_type m_text;
};

}   // namespace cookjson

#endif  // COOKJSON_READER_H
