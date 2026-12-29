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
#ifndef COOKJSON_WRITER_H
#define COOKJSON_WRITER_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>

#include "buffer.h"
#include "encoding.h"
#include "exception.h"
#include "format.h"
#include "output.h"
#include "scan.h"
#include "string.h"
#include "value.h"

namespace cookjson
{

/**
 * Writes JSON piece by piece.
 *
 * The output gets the last part in finish (), so always call it at the end.
 * After an exception from the output or the allocator, the writer cannot be used
 * anymore, and its functions throw an exception with JsonError::STATE.
 *
 * @tparam  Output
 *          the type of the output, such as StringOutput.  It also decides
 *          between UTF-8 and UTF-16.
 * @tparam  Allocator
 *          the allocator for the memory of the writer.
 * @since   1.0
 */
template<class Output, class Allocator = std::allocator<char> >
class JsonWriter
{
public:
    /**
     * The character type.
     *
     * @since   1.0
     */
    typedef typename Output::char_type  char_type;

    /**
     * The type of references to strings.
     *
     * @since   1.0
     */
    typedef BasicStringRef<char_type>   string_ref_type;

    /**
     * Constructor.
     *
     * @param   output
     *          the output, which must outlive the writer.
     * @param   indent
     *          the number of spaces to indent each level with, or 0 to write
     *          everything in one line.
     * @param   writeBOM
     *          whether to start with a byte order mark, for programs that need
     *          one to recognize the encoding.
     * @param   allocator
     *          the allocator for the memory of the writer.
     * @since   1.0
     */
    explicit JsonWriter (Output& output, unsigned int indent = 0, bool writeBOM = false,
                         const Allocator& allocator = Allocator ())
    : m_output (output),
      m_levels (RebindAllocator<unsigned char> (allocator)),
      m_pos (m_buffer),
      m_indent (indent),
      m_state (State::ROOT),
      m_maxDecimalPlaces (-1),
      m_validateEncoding (false),
      m_writeNanAndInfinity (false),
      m_escapeNonAscii (false),
      m_arrayLine (0)
    {
        if (writeBOM)
        {
            m_pos = addBOM (m_pos);
        }
    }

    JsonWriter (const JsonWriter&) = delete;
    JsonWriter& operator= (const JsonWriter&) = delete;

    /**
     * Check if the encoding of strings is validated.
     *
     * @return  whether it is validated.
     * @since   1.0
     */
    bool isValidateEncoding () const { return m_validateEncoding; }

    /**
     * Set whether to check that keys, strings and the text for writeRaw () are
     * valid UTF-8 or UTF-16.  The default is false, since it takes time.
     *
     * If one is not, the function that writes it throws an exception with
     * JsonError::SYNTAX, and does not write it.
     *
     * @param   validateEncoding
     *          whether to check the encoding.
     * @since   1.0
     */
    void setValidateEncoding (bool validateEncoding) { m_validateEncoding = validateEncoding; }

    /**
     * Check if arrays are written in one line when the document is indented.
     *
     * @return  whether they are.
     * @since   1.0
     */
    bool isSingleLineArrays () const { return m_arrayLine != 0; }

    /**
     * Set whether arrays that start from now on are written in one line, such
     * as [10, 20, 30], when the document is indented.  The default is false,
     * which puts each element in its own line.
     *
     * An object in such an array is still indented, in several lines.  An array
     * keeps the setting that it started with, so it can be changed between
     * arrays.  Without indentation, this changes nothing.
     *
     * @param   singleLineArrays
     *          whether to write arrays in one line.
     * @since   1.0
     */
    void setSingleLineArrays (bool singleLineArrays) { m_arrayLine = singleLineArrays ? SINGLE_LINE : 0; }

    /**
     * Check if NaN, Infinity and -Infinity are written for numbers that are
     * not finite.
     *
     * @return  whether they are written.
     * @since   1.0
     */
    bool isWriteNanAndInfinity () const { return m_writeNanAndInfinity; }

    /**
     * Set whether to write NaN, Infinity and -Infinity for numbers that are not
     * finite.  The default is false, which throws an exception for them, since
     * JSON does not have them.  A reader reads them with
     * JsonReader::setAllowNanAndInfinity (true).
     *
     * @param   writeNanAndInfinity
     *          whether to write them.
     * @since   1.0
     */
    void setWriteNanAndInfinity (bool writeNanAndInfinity) { m_writeNanAndInfinity = writeNanAndInfinity; }

    /**
     * Get the most digits that are written after the decimal point.
     *
     * @return  the number, or -1 if there is no limit.
     * @since   1.0
     */
    int getMaxDecimalPlaces () const { return m_maxDecimalPlaces; }

    /**
     * Set the most digits to write after the decimal point of floating point
     * numbers, such as 2 for 0.33 instead of 0.3333333333333333.  The default
     * is -1, for no limit, which writes the fewest digits that are read as the
     * same double.
     *
     * Numbers are rounded, with halfway cases to even digits, as printf ()
     * does.  A number that is rounded to 0 is written as 0.0, or -0.0 if it is
     * negative.  Small numbers that are written with an exponent are rounded
     * as well, so 1.04e-10 is 1e-10 with 10 places.  With 0 places, 3.4 is
     * 3.0, since a floating point number always has a fraction or an exponent.
     * Integers are not changed.
     *
     * @param   places
     *          the number of digits, or a negative number for no limit.
     * @since   1.0
     */
    void setMaxDecimalPlaces (int places) { m_maxDecimalPlaces = places < 0 ? -1 : places; }

    /**
     * Check if characters that are not ASCII are written as \\u escapes.
     *
     * @return  whether they are.
     * @since   1.0
     */
    bool isEscapeNonAscii () const { return m_escapeNonAscii; }

    /**
     * Set whether characters that are not ASCII are written as \\u escapes in
     * keys and strings, such as \\u00e9 for an e with an accent, so that the
     * document is all ASCII.  The default is false, which writes them as they
     * are.  The text for writeRaw () is not changed.
     *
     * The text has to be valid UTF-8 or UTF-16 then.  If it is not, the
     * function that writes it throws an exception with JsonError::SYNTAX, and
     * does not write it.
     *
     * @param   escapeNonAscii
     *          whether to escape them.
     * @since   1.0
     */
    void setEscapeNonAscii (bool escapeNonAscii) { m_escapeNonAscii = escapeNonAscii; }

    /**
     * Start an object, as a value.
     *
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here, such as in an
     *          object without a key, or after the document is complete.
     * @since   1.0
     */
    void startObject () { startStructure ('{', State::FIRST_KEY); }

    /**
     * Write a key, and start an object as its value.
     *
     * @param   key
     *          the key.
     * @throws  JsonException
     *          with JsonError::STATE if this is not where an object needs a
     *          key.
     * @since   1.0
     */
    void
    startObject (const string_ref_type& key)
    {
        writeKey (key);
        startObject ();
    }

    /**
     * Write a key, and start an object as its value.
     *
     * @param   key
     *          the key, a NUL terminated string.  It must not be a null pointer.
     * @throws  JsonException
     *          with JsonError::STATE if this is not where an object needs a
     *          key.
     * @since   1.0
     */
    void startObject (const char_type* key) { startObject (string_ref_type (key)); }

    /**
     * Not available, since a key cannot be null.
     *
     * @since   1.0
     */
    void startObject (std::nullptr_t) = delete;

    /**
     * End the current object.
     *
     * @throws  JsonException
     *          with JsonError::STATE if this is not in an object, or if a key has
     *          no value yet.
     * @since   1.0
     */
    void endObject () { endStructure ('}', State::FIRST_KEY, State::NEXT_KEY, "endObject ()"); }

    /**
     * Start an array, as a value.
     *
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    void startArray () { startStructure ('[', State::FIRST_ELEMENT); }

    /**
     * Write a key, and start an array as its value.
     *
     * @param   key
     *          the key.
     * @throws  JsonException
     *          with JsonError::STATE if this is not where an object needs a
     *          key.
     * @since   1.0
     */
    void
    startArray (const string_ref_type& key)
    {
        writeKey (key);
        startArray ();
    }

    /**
     * Write a key, and start an array as its value.
     *
     * @param   key
     *          the key, a NUL terminated string.  It must not be a null pointer.
     * @throws  JsonException
     *          with JsonError::STATE if this is not where an object needs a
     *          key.
     * @since   1.0
     */
    void startArray (const char_type* key) { startArray (string_ref_type (key)); }

    /**
     * Not available, since a key cannot be null.
     *
     * @since   1.0
     */
    void startArray (std::nullptr_t) = delete;

    /**
     * End the current array.
     *
     * @throws  JsonException
     *          with JsonError::STATE if this is not in an array.
     * @since   1.0
     */
    void endArray () { endStructure (']', State::FIRST_ELEMENT, State::NEXT_ELEMENT, "endArray ()"); }

    /**
     * Write a key of an object.  Its value has to follow.
     *
     * It is not checked if the object already has this key.
     *
     * @param   key
     *          the key.
     * @throws  JsonException
     *          with JsonError::STATE if this is not where an object needs a
     *          key.
     * @since   1.0
     */
    void
    writeKey (const string_ref_type& key)
    {
        if (m_state != State::NEXT_KEY && m_state != State::FIRST_KEY)
        {
            throwStateError ("writeKey ()");
        }
        checkEncoding (key);
        char_type* out = writeString (startItem (m_state == State::FIRST_KEY, 1), key);
        *out++ = ':';
        if (m_indent != 0)
        {
            *out++ = ' ';
        }
        m_pos = out;
        m_state = State::AFTER_KEY;
    }

    /**
     * Write a key of an object.  Its value has to follow.
     *
     * It is not checked if the object already has this key.
     *
     * @param   key
     *          the key, a NUL terminated string.  It must not be a null pointer.
     * @throws  JsonException
     *          with JsonError::STATE if this is not where an object needs a
     *          key.
     * @since   1.0
     */
    void writeKey (const char_type* key) { writeKey (string_ref_type (key)); }

    /**
     * Not available, since a key cannot be null.
     *
     * @since   1.0
     */
    void writeKey (std::nullptr_t) = delete;

    /**
     * Write null.
     *
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    void
    write (std::nullptr_t)
    {
        writeLiteral ("null", 4);
    }

    /**
     * Write true or false.  Pointers do not convert to it.
     *
     * @tparam  T
     *          bool.
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    template<class T, typename std::enable_if<std::is_same<T, bool>::value, int>::type = 0>
    void
    write (T value)
    {
        if (value)
        {
            writeLiteral ("true", 4);
        }
        else
        {
            writeLiteral ("false", 5);
        }
    }

    /**
     * Write an integer of any type, but not a character such as 'a'.
     *
     * @tparam  T
     *          the integer type.
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    template<class T, typename std::enable_if<IsJsonInteger<T>::value, int>::type = 0>
    void
    write (T value)
    {
        static_assert (sizeof (T) <= sizeof (std::int64_t), "the integer type is too large");

        typedef typename std::conditional<std::is_signed<T>::value, std::int64_t, std::uint64_t>::type Wide;
        m_pos = NumberFormatter::format (static_cast<Wide> (value), startValue (NumberFormatter::MAX_SIZE));
    }

    /**
     * Write a floating point number, as a double.
     *
     * It gets the fewest digits that are still read as the same double, and a
     * fraction or an exponent, such as 2.0.
     *
     * @tparam  T
     *          the floating point type.
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::RANGE if it is infinite or not a number, since
     *          JSON does not have these, or with JsonError::STATE if a value is
     *          not valid here.
     * @since   1.0
     */
    template<class T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0>
    void
    write (T value)
    {
        const double number = static_cast<double> (value);
        if (!std::isfinite (number))
        {
            writeNonFinite (number);
        }
        else if (m_maxDecimalPlaces < 0)
        {
            m_pos = NumberFormatter::format (number, startValue (NumberFormatter::MAX_SIZE));
        }
        else
        {
            m_pos = NumberFormatter::format (number, static_cast<unsigned int> (m_maxDecimalPlaces),
                                             startValue (NumberFormatter::MAX_SIZE));
        }
    }

    /**
     * Write a string.
     *
     * Only quotes, backslashes and control characters are escaped.  It is only
     * checked if the text is valid UTF-8 or UTF-16 after
     * setValidateEncoding (true).
     *
     * For characters that are not NUL terminated, put the pointer and the size
     * in braces: write ({text, size}).  Without them, it would be a key and a
     * number.
     *
     * @param   text
     *          the string.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    void
    write (const string_ref_type& text)
    {
        checkEncoding (text);
        m_pos = writeString (startValue (1), text);
    }

    /**
     * Write a string.
     *
     * @param   text
     *          a NUL terminated string.  It must not be a null pointer: use
     *          write (nullptr) to write null.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    void write (const char_type* text) { write (string_ref_type (text)); }

    /**
     * Write a string.
     *
     * @tparam  Traits
     *          the character traits of the string.
     * @tparam  StringAllocator
     *          the allocator of the string.
     * @param   text
     *          the string.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    template<class Traits, class StringAllocator>
    void
    write (const std::basic_string<char_type, Traits, StringAllocator>& text)
    {
        write (string_ref_type (text));
    }

    /**
     * Write a value with everything in it.
     *
     * @tparam  ValueAllocator
     *          the allocator of the value.
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::RANGE if a number in it is infinite, or with
     *          JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    template<class ValueAllocator>
    void
    write (const BasicJsonValue<char_type, ValueAllocator>& value)
    {
        typedef BasicJsonValue<char_type, ValueAllocator> Value;
        // The kinds of numbers are between KIND_INT and KIND_INTEGRAL_DOUBLE.
        const auto kind = value.m_data.large.kind;
        if (kind >= Value::KIND_INT && kind <= Value::KIND_INTEGRAL_DOUBLE)
        {
            writeNumber (value);
        }
        else if (kind == Value::KIND_SHORT_STRING || kind == Value::KIND_STRING)
        {
            write (value.getText ());
        }
        else if (kind == Value::KIND_ARRAY)
        {
            startArray ();
            for (const auto& element : value.getArray ())
            {
                write (element);
            }
            endArray ();
        }
        else if (kind == Value::KIND_OBJECT)
        {
            startObject ();
            for (const auto& member : value.getObject ())
            {
                write (member.getKey (), member.getValue ());
            }
            endObject ();
        }
        else if (kind == Value::KIND_NULL)
        {
            write (nullptr);
        }
        else
        {
            write (kind == Value::KIND_TRUE);
        }
    }

    /**
     * Write a key and its value.
     *
     * @tparam  T
     *          the type of the value.
     * @param   key
     *          the key.
     * @param   value
     *          anything that write (value) accepts.
     * @throws  JsonException
     *          as writeKey (key) and write (value) do.
     * @since   1.0
     */
    template<class T>
    void
    write (const string_ref_type& key, const T& value)
    {
        writeKey (key);
        write (value);
    }

    /**
     * Write a key and its value.
     *
     * @tparam  T
     *          the type of the value.
     * @param   key
     *          the key, a NUL terminated string.  It must not be a null pointer.
     * @param   value
     *          anything that write (value) accepts.
     * @throws  JsonException
     *          as writeKey (key) and write (value) do.
     * @since   1.0
     */
    template<class T>
    void
    write (const char_type* key, const T& value)
    {
        write (string_ref_type (key), value);
    }

    /**
     * Not available, since a key cannot be null.
     *
     * @tparam  T
     *          the type of the value.
     * @since   1.0
     */
    template<class T>
    void write (std::nullptr_t, const T& value) = delete;

    /**
     * Write text that is already JSON, as a value.
     *
     * It is written as it is, and not checked: it has to be exactly one value,
     * or the document is not valid.  It is not indented.
     *
     * @param   json
     *          the JSON text of the value.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    void
    writeRaw (const string_ref_type& json)
    {
        if (m_validateEncoding)
        {
            checkText (json.begin (), json.end ());
        }
        char_type* out = startValue (0);
        writePart (json.data (), json.size (), out);
        m_pos = out;
    }

    /**
     * Write text that is already JSON, as a value.
     *
     * It is written as it is, and not checked: it has to be exactly one value,
     * or the document is not valid.  It is not indented.
     *
     * @param   json
     *          the JSON text of the value, a NUL terminated string.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     * @since   1.0
     */
    void writeRaw (const char_type* json) { writeRaw (string_ref_type (json)); }

    /**
     * Not available, since the text cannot be null.
     *
     * @since   1.0
     */
    void writeRaw (std::nullptr_t) = delete;

    /**
     * Write a key, and text that is already JSON as its value.
     *
     * @param   key
     *          the key.
     * @param   json
     *          the JSON text of the value.
     *          See writeRaw (json).
     * @throws  JsonException
     *          as writeKey (key) and writeRaw (json) do.
     * @since   1.0
     */
    void
    writeRaw (const string_ref_type& key, const string_ref_type& json)
    {
        writeKey (key);
        writeRaw (json);
    }

    /**
     * Write a key, and text that is already JSON as its value.
     *
     * @param   key
     *          the key, a NUL terminated string.
     * @param   json
     *          the JSON text of the value, a NUL terminated string.
     *          See writeRaw (json).
     * @throws  JsonException
     *          as writeKey (key) and writeRaw (json) do.
     * @since   1.0
     */
    void
    writeRaw (const char_type* key, const char_type* json)
    {
        writeRaw (string_ref_type (key), string_ref_type (json));
    }

    /**
     * Not available, since a key cannot be null.
     *
     * @since   1.0
     */
    void writeRaw (std::nullptr_t, const string_ref_type& json) = delete;

    /**
     * Not available, since the text cannot be null.
     *
     * @since   1.0
     */
    void writeRaw (const string_ref_type& key, std::nullptr_t) = delete;

    /**
     * Check that the document is complete, and give the last part of it to the
     * output.
     *
     * @throws  JsonException
     *          with JsonError::STATE if there is no value, if an object or
     *          array was not ended, or if the output or the allocator has
     *          thrown before.  Errors of the output also come through, here and
     *          from all functions that write something.
     * @since   1.0
     */
    void
    finish ()
    {
        if (m_state != State::DONE)
        {
            throw JsonException (JsonError::STATE, m_state == State::FAILED ? "the writer has failed before"
                                                                            : "the document is not complete");
        }
        flush (m_pos);
    }

private:
    template<class T>
    using RebindAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<T>;

    /** The size of a character, to select the functions for an encoding. */
    typedef std::integral_constant<std::size_t, sizeof (char_type)> CharSize;
    typedef std::integral_constant<std::size_t, 1>  Utf8;
    typedef std::integral_constant<std::size_t, 2>  Utf16;

    /** What can follow. */
    enum class State : unsigned char
    {
        ROOT,           // the root value
        FIRST_KEY,      // a key, or the end of the empty object
        NEXT_KEY,
        AFTER_KEY,      // the value of a key
        FIRST_ELEMENT,  // a value, or the end of the empty array
        NEXT_ELEMENT,
        DONE,           // nothing
        FAILED
    };

    // Added to the state in m_levels for an array in one line
    static const unsigned char SINGLE_LINE = 0x80;

    // It has to be larger than any number.
    static const std::size_t BUFFER_SIZE = 1024;

    // Up to this size, looking for escapes and copying at the same time is faster.
    static const std::ptrdiff_t SHORT_TEXT = 64;

    /*
     * The functions below write to a pointer that they get and return, since a
     * local variable is faster than changing m_pos for each character.
     */

    /** Make space in the buffer behind a position, and get the new position. */
    char_type*
    reserve (char_type* out, std::size_t size)
    {
        return static_cast<std::size_t> (m_buffer + BUFFER_SIZE - out) < size ? flush (out) : out;
    }

    /** Give the buffer up to a position to the output, and get its start. */
    COOKJSON_NOINLINE char_type*
    flush (const char_type* end)
    {
        m_pos = m_buffer;
        if (end != m_buffer)
        {
            writeOutput (m_buffer, static_cast<std::size_t> (end - m_buffer));
        }
        return m_buffer;
    }

    /** Give characters to the output.  If it throws, the writer has failed. */
    void
    writeOutput (const char_type* text, std::size_t size)
    {
        const State state = m_state;
        m_state = State::FAILED;
        m_output.write (text, size);
        m_state = state;
    }

    /** Add a byte order mark in UTF-8. */
    static char*
    addBOM (char* pos)
    {
        *pos++ = '\xef';
        *pos++ = '\xbb';
        *pos++ = '\xbf';
        return pos;
    }

    /** Add a byte order mark in UTF-16. */
    static char16_t*
    addBOM (char16_t* pos)
    {
        *pos++ = 0xfeff;
        return pos;
    }

    /**
     * Start a key or an element: write the comma, and a new line.
     *
     * @return  the position, with space for a number of characters.
     */
    char_type*
    startItem (bool first, std::size_t size)
    {
        char_type* out = reserve (m_pos, size + 1);
        if (!first)
        {
            *out++ = ',';
        }
        return m_indent == 0 ? out : startIndentedItem (out, first, size);
    }

    COOKJSON_NOINLINE char_type*
    startIndentedItem (char_type* out, bool first, std::size_t size)
    {
        if ((m_levels.back () & SINGLE_LINE) == 0)
        {
            return reserve (startLine (out), size);
        }
        out = reserve (out, size + 1);
        if (!first)
        {
            *out++ = ' ';
        }
        return out;
    }

    COOKJSON_NOINLINE char_type*
    startLine (char_type* out)
    {
        out = reserve (out, 1);
        *out++ = '\n';
        for (std::size_t spaces = m_levels.size () * m_indent; spaces != 0;)
        {
            out = reserve (out, 1);
            const std::size_t count = (std::min) (spaces, static_cast<std::size_t> (m_buffer + BUFFER_SIZE - out));
            out = std::fill_n (out, count, static_cast<char_type> (' '));
            spaces -= count;
        }
        return out;
    }

    /**
     * Write what is before a value, and set the state after it.
     *
     * @return  the position, with space for a number of characters.
     */
    char_type*
    startValue (std::size_t size)
    {
        if (m_state == State::NEXT_ELEMENT || m_state == State::FIRST_ELEMENT)
        {
            char_type* const out = startItem (m_state == State::FIRST_ELEMENT, size);
            m_state = State::NEXT_ELEMENT;
            return out;
        }
        if (m_state == State::AFTER_KEY)
        {
            m_state = State::NEXT_KEY;
        }
        else if (m_state == State::ROOT)
        {
            m_state = State::DONE;
        }
        else
        {
            throw JsonException (JsonError::STATE,
                                 m_state == State::DONE     ? "the document is already complete"
                                 : m_state == State::FAILED ? "the writer has failed before"
                                                            : "a value in an object needs a key");
        }
        return reserve (m_pos, size);
    }

    void
    startStructure (char ch, State state)
    {
        char_type* const out = startValue (1);
        const unsigned char level = static_cast<unsigned char> (static_cast<unsigned char> (m_state) |
                                                               (ch == '[' ? m_arrayLine : 0));
        m_state = State::FAILED;        // stays if there is not enough memory
        m_levels.push (level);
        *out = static_cast<char_type> (ch);
        m_pos = out + 1;
        m_state = state;
    }

    void
    endStructure (char ch, State first, State next, const char* function)
    {
        if (m_state != first && m_state != next)
        {
            throwStateError (function);
        }
        const unsigned char level = m_levels.back ();
        const bool sameLine = m_state == first || (level & SINGLE_LINE) != 0;
        m_state = static_cast<State> (level & ~SINGLE_LINE);
        m_levels.pop ();
        char_type* const out = reserve (m_indent == 0 || sameLine ? m_pos : startLine (m_pos), 1);
        *out = static_cast<char_type> (ch);
        m_pos = out + 1;
    }

    /** Write a value that is always the same. */
    void
    writeLiteral (const char* text, std::size_t size)
    {
        m_pos = std::copy (text, text + size, startValue (size));
    }

    template<class ValueAllocator>
    void
    writeNumber (const BasicJsonValue<char_type, ValueAllocator>& value)
    {
        typedef BasicJsonValue<char_type, ValueAllocator> Value;
        const auto& large = value.m_data.large;
        if (large.kind == Value::KIND_INT)
        {
            write (large.intValue);
        }
        else if (large.kind == Value::KIND_DOUBLE)
        {
            write (large.doubleValue);
        }
        else if (large.kind == Value::KIND_UINT)
        {
            write (large.uintValue);
        }
        else
        {
            // -0, or too large for an integer
            const double number = large.doubleValue;
            if (number == 0)
            {
                writeLiteral ("-0", 2);
            }
            else if (!std::isfinite (number))
            {
                writeNonFinite (number);
            }
            else
            {
                m_pos = NumberFormatter::formatInteger (number, startValue (NumberFormatter::MAX_INTEGER_SIZE));
            }
        }
    }

    /**
     * Write a string with its quotes.
     *
     * @param   out
     *          the position, with space for a character.
     * @param   text
     *          the string.
     * @return  the new position, with space for 2 characters.
     */
    char_type*
    writeString (char_type* out, const string_ref_type& text)
    {
        if (m_escapeNonAscii)
        {
            return writeAsciiString (out, text);
        }
        const char_type* pos = text.begin ();
        const char_type* const end = text.end ();
        *out++ = '"';
        while ((pos = writeText (pos, end, out)) != end)
        {
            // Escapes often follow each other.
            do
            {
                out = writeEscape (static_cast<unsigned int> (*pos), reserve (out, 6));
                ++pos;
            }
            while (pos != end && needsEscape (*pos));
        }
        out = reserve (out, 3);
        *out++ = '"';
        return out;
    }

    /**
     * Write the characters before the first one that needs an escape.
     *
     * @return  the position of that character, or end.
     */
    const char_type*
    writeText (const char_type* pos, const char_type* end, char_type*& out)
    {
        if (end - pos <= SHORT_TEXT)
        {
            out = reserve (out, SHORT_TEXT + CharBlock<char_type>::SIZE);
            return copyStringPart (pos, end, out);
        }
        const char_type* const next = findStringEnd (pos, end);
        writePart (pos, static_cast<std::size_t> (next - pos), out);
        return next;
    }

    /** Write characters as they are. */
    void
    writePart (const char_type* pos, std::size_t size, char_type*& out)
    {
        out = reserve (out, size);
        if (size > BUFFER_SIZE)
        {
            writeOutput (pos, size);        // without a copy
        }
        else if (size != 0)
        {
            std::memcpy (out, pos, size * sizeof (char_type));
            out += size;
        }
    }

    static bool
    needsEscape (char_type ch)
    {
        return ch == '"' || ch == '\\' || static_cast<typename std::make_unsigned<char_type>::type> (ch) < 0x20;
    }

    /** Write an escape.  There must be space for 6 characters. */
    static char_type*
    writeEscape (unsigned int ch, char_type* out)
    {
        static const char shortEscapes[] = "btn\0fr";       // from 8 on
        static const char hexDigits[] = "0123456789abcdef";

        *out++ = '\\';
        if (ch >= 0x20)
        {
            *out++ = static_cast<char_type> (ch);
        }
        else if (ch >= 8 && ch <= 13 && ch != 11)
        {
            *out++ = static_cast<char_type> (shortEscapes[ch - 8]);
        }
        else
        {
            *out++ = 'u';
            *out++ = '0';
            *out++ = '0';
            *out++ = static_cast<char_type> (hexDigits[ch >> 4]);
            *out++ = static_cast<char_type> (hexDigits[ch & 15]);
        }
        return out;
    }

    /** Check a key or a string, if its encoding has to be valid. */
    void
    checkEncoding (const string_ref_type& text) const
    {
        if (m_validateEncoding || m_escapeNonAscii)
        {
            checkText (text.begin (), text.end ());
        }
    }

    /** Write NaN or infinity, or throw the exception for it. */
    COOKJSON_NOINLINE void
    writeNonFinite (double value)
    {
        if (!m_writeNanAndInfinity)
        {
            throw JsonException (JsonError::RANGE, "JSON does not have infinity or NaN");
        }
        if (std::isnan (value))
        {
            writeLiteral ("NaN", 3);
        }
        else if (value > 0)
        {
            writeLiteral ("Infinity", 8);
        }
        else
        {
            writeLiteral ("-Infinity", 9);
        }
    }

    /** Write a string with its quotes, with \\u escapes for all that is not ASCII. */
    COOKJSON_NOINLINE char_type*
    writeAsciiString (char_type* out, const string_ref_type& text)
    {
        static const char hexDigits[] = "0123456789abcdef";

        *out++ = '"';
        const char_type* pos = text.begin ();
        while (pos != text.end ())
        {
            out = reserve (out, 15);
            const std::uint32_t code = nextCodePoint (pos, CharSize ());
            if (code < 0x80)
            {
                const char_type ch = static_cast<char_type> (code);
                out = needsEscape (ch) ? writeEscape (code, out) : (*out = ch, out + 1);
                continue;
            }
            std::uint32_t units[2] = { code, 0 };
            if (code >= 0x10000)
            {
                units[0] = 0xd800 + ((code - 0x10000) >> 10);
                units[1] = 0xdc00 + ((code - 0x10000) & 0x3ff);
            }
            for (const std::uint32_t unit : units)
            {
                if (unit != 0)
                {
                    *out++ = '\\';
                    *out++ = 'u';
                    for (int shift = 12; shift >= 0; shift -= 4)
                    {
                        *out++ = static_cast<char_type> (hexDigits[(unit >> shift) & 15]);
                    }
                }
            }
        }
        out = reserve (out, 3);
        *out++ = '"';
        return out;
    }

    /** Get the code point at a position of valid UTF-8, and move behind it. */
    static std::uint32_t
    nextCodePoint (const char_type*& pos, Utf8)
    {
        const std::uint32_t first = static_cast<unsigned char> (*pos++);
        if (first < 0x80)
        {
            return first;
        }
        const int size = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : 1;
        std::uint32_t code = first & (0x3f >> size);
        for (int i = 0; i < size; ++i)
        {
            code = (code << 6) | (static_cast<unsigned char> (*pos++) & 0x3f);
        }
        return code;
    }

    /** Get the code unit at a position of valid UTF-16, and move behind it. */
    static std::uint32_t
    nextCodePoint (const char_type*& pos, Utf16)
    {
        return static_cast<char16_t> (*pos++);
    }

    [[noreturn]] COOKJSON_NOINLINE static void
    throwStateError (const char* function)
    {
        char msg[96];
        std::snprintf (msg, sizeof (msg), "%s cannot be called here", function);
        throw JsonException (JsonError::STATE, msg);
    }

    Output&     m_output;
    // The state after each object and array that is not ended, and SINGLE_LINE
    Stack<unsigned char, RebindAllocator<unsigned char> >   m_levels;
    char_type*      m_pos;          // the end of the used part of the buffer
    unsigned int    m_indent;
    State           m_state;
    int             m_maxDecimalPlaces;     // -1 for no limit
    bool            m_validateEncoding;
    bool            m_writeNanAndInfinity;
    bool            m_escapeNonAscii;
    unsigned char   m_arrayLine;        // SINGLE_LINE or 0, for new arrays
    char_type       m_buffer[BUFFER_SIZE];
};

/**
 * Write a value to a string, as JSON.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  Allocator
 *          the allocator of the value.
 * @param   value
 *          the value.
 * @param   indent
 *          the number of spaces to indent each level with, or 0 to write
 *          everything in one line.
 * @return  a std::string, or a std::u16string for a Utf16JsonValue.
 * @throws  JsonException
 *          with JsonError::RANGE if a number is infinite or not a number.
 * @since   1.0
 */
template<class Char, class Allocator>
std::basic_string<Char>
toJson (const BasicJsonValue<Char, Allocator>& value, unsigned int indent = 0)
{
    typedef BasicStringOutput<std::basic_string<Char> > Output;

    std::basic_string<Char> json;
    Output output (json);
    JsonWriter<Output> writer (output, indent);
    writer.write (value);
    writer.finish ();
    return json;
}

}   // namespace cookjson

#endif  // COOKJSON_WRITER_H
