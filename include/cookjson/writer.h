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
#include <vector>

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
 * After an exception from the output, the writer cannot be used anymore.
 *
 * @tparam  Output
 *          the type of the output, such as StringOutput.  It also decides
 *          between UTF-8 and UTF-16.
 * @tparam  Allocator
 *          the allocator for the memory of the writer.
 */
template<class Output, class Allocator = std::allocator<char> >
class JsonWriter
{
public:
    /** The character type. */
    typedef typename Output::char_type  char_type;
    /** The type of references to strings. */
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
     */
    explicit JsonWriter (Output& output, unsigned int indent = 0, bool writeBOM = false,
                         const Allocator& allocator = Allocator ())
    : m_output (output),
      m_buffer (BUFFER_SIZE, char_type (), RebindAllocator<char_type> (allocator)),
      m_levels (RebindAllocator<State> (allocator)),
      m_size (0),
      m_indent (indent),
      m_state (State::ROOT)
    {
        if (writeBOM)
        {
            setEnd (addBOM (getEnd ()));
        }
    }

    JsonWriter (const JsonWriter&) = delete;
    JsonWriter& operator= (const JsonWriter&) = delete;

    /**
     * Start an object, as a value.
     *
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here, such as in an
     *          object without a key, or after the document is complete.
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
     */
    void startObject (const char_type* key) { startObject (string_ref_type (key)); }

    /** Not available, since a key cannot be null. */
    void startObject (std::nullptr_t) = delete;

    /**
     * End the current object.
     *
     * @throws  JsonException
     *          with JsonError::STATE if this is not in an object, or if a key has
     *          no value yet.
     */
    void endObject () { endStructure ('}', State::FIRST_KEY, State::NEXT_KEY, "endObject ()"); }

    /**
     * Start an array, as a value.
     *
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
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
     */
    void startArray (const char_type* key) { startArray (string_ref_type (key)); }

    /** Not available, since a key cannot be null. */
    void startArray (std::nullptr_t) = delete;

    /**
     * End the current array.
     *
     * @throws  JsonException
     *          with JsonError::STATE if this is not in an array.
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
     */
    void
    writeKey (const string_ref_type& key)
    {
        if (m_state != State::NEXT_KEY && m_state != State::FIRST_KEY)
        {
            throwStateError ("writeKey ()");
        }
        startItem (m_state == State::FIRST_KEY);
        writeString (key);
        reserve (2);
        add (':');
        if (m_indent != 0)
        {
            add (' ');
        }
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
     */
    void writeKey (const char_type* key) { writeKey (string_ref_type (key)); }

    /** Not available, since a key cannot be null. */
    void writeKey (std::nullptr_t) = delete;

    /**
     * Write null.
     *
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     */
    void
    write (std::nullptr_t)
    {
        startValue ();
        writeLiteral ("null", 4);
    }

    /**
     * Write true or false.  Pointers do not convert to it.
     *
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     */
    template<class T, typename std::enable_if<std::is_same<T, bool>::value, int>::type = 0>
    void
    write (T value)
    {
        startValue ();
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
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     */
    template<class T, typename std::enable_if<IsJsonInteger<T>::value, int>::type = 0>
    void
    write (T value)
    {
        static_assert (sizeof (T) <= sizeof (std::int64_t), "the integer type is too large");

        typedef typename std::conditional<std::is_signed<T>::value, std::int64_t, std::uint64_t>::type Wide;
        startValue ();
        reserve (NumberFormatter::MAX_SIZE);
        setEnd (NumberFormatter::format (static_cast<Wide> (value), getEnd ()));
    }

    /**
     * Write a floating point number, as a double.
     *
     * It gets the fewest digits that are still read as the same double, and a
     * fraction or an exponent, such as 2.0.
     *
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::RANGE if it is infinite or not a number, since
     *          JSON does not have these, or with JsonError::STATE if a value is
     *          not valid here.
     */
    template<class T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0>
    void
    write (T value)
    {
        const double number = static_cast<double> (value);
        checkFinite (number);
        startValue ();
        reserve (NumberFormatter::MAX_SIZE);
        setEnd (NumberFormatter::format (number, getEnd ()));
    }

    /**
     * Write a string.
     *
     * Only quotes, backslashes and control characters are escaped.  It is not
     * checked if the text is valid UTF-8 or UTF-16.
     *
     * For characters that are not NUL terminated, put the pointer and the size
     * in braces: write ({text, size}).  Without them, it would be a key and a
     * number.
     *
     * @param   text
     *          the string.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     */
    void
    write (const string_ref_type& text)
    {
        startValue ();
        writeString (text);
    }

    /**
     * Write a string.
     *
     * @param   text
     *          a NUL terminated string.  It must not be a null pointer: use
     *          write (nullptr) to write null.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
     */
    void write (const char_type* text) { write (string_ref_type (text)); }

    /**
     * Write a string.
     *
     * @param   text
     *          the string.
     * @throws  JsonException
     *          with JsonError::STATE if a value is not valid here.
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
     * @param   value
     *          the value.
     * @throws  JsonException
     *          with JsonError::RANGE if a number in it is infinite, or with
     *          JsonError::STATE if a value is not valid here.
     */
    template<class ValueAllocator>
    void
    write (const BasicJsonValue<char_type, ValueAllocator>& value)
    {
        switch (value.getType ())
        {
            case JsonType::NULL_VALUE:
                write (nullptr);
                break;
            case JsonType::BOOLEAN:
                write (value.getBool ());
                break;
            case JsonType::NUMBER:
                writeNumber (value);
                break;
            case JsonType::STRING:
                write (value.getString ());
                break;
            case JsonType::ARRAY:
                startArray ();
                for (const auto& element : value.getArray ())
                {
                    write (element);
                }
                endArray ();
                break;
            case JsonType::OBJECT:
                startObject ();
                for (const auto& member : value.getObject ())
                {
                    write (member.getKey (), member.getValue ());
                }
                endObject ();
                break;
        }
    }

    /**
     * Write a key and its value.
     *
     * @param   key
     *          the key.
     * @param   value
     *          anything that write (value) accepts.
     * @throws  JsonException
     *          as writeKey (key) and write (value) do.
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
     * @param   key
     *          the key, a NUL terminated string.  It must not be a null pointer.
     * @param   value
     *          anything that write (value) accepts.
     * @throws  JsonException
     *          as writeKey (key) and write (value) do.
     */
    template<class T>
    void
    write (const char_type* key, const T& value)
    {
        write (string_ref_type (key), value);
    }

    /** Not available, since a key cannot be null. */
    template<class T>
    void write (std::nullptr_t, const T& value) = delete;

    /**
     * Check that the document is complete, and give the last part of it to the
     * output.
     *
     * @throws  JsonException
     *          with JsonError::STATE if there is no value, or if an object or
     *          array was not ended.  Errors of the output also come through,
     *          here and from all functions that write something.
     */
    void
    finish ()
    {
        if (m_state != State::DONE)
        {
            throw JsonException (JsonError::STATE, "the document is not complete");
        }
        flush ();
    }

private:
    template<class T>
    using RebindAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<T>;

    /** What can follow. */
    enum class State : unsigned char
    {
        ROOT,           // the root value
        FIRST_KEY,      // a key, or the end of the empty object
        NEXT_KEY,
        AFTER_KEY,      // the value of a key
        FIRST_ELEMENT,  // a value, or the end of the empty array
        NEXT_ELEMENT,
        DONE            // nothing
    };

    // It has to be larger than any number.
    static const std::size_t BUFFER_SIZE = 1024;

    /** Make space in the buffer. */
    void
    reserve (std::size_t size)
    {
        if (BUFFER_SIZE - m_size < size)
        {
            flush ();
        }
    }

    void
    flush ()
    {
        const std::size_t size = m_size;
        m_size = 0;
        if (size != 0)
        {
            m_output.write (m_buffer.data (), size);
        }
    }

    /** Add a character.  There must be space for it. */
    void add (char ch) { m_buffer[m_size++] = static_cast<char_type> (ch); }

    char_type* getEnd () { return m_buffer.data () + m_size; }

    void setEnd (const char_type* end) { m_size = static_cast<std::size_t> (end - m_buffer.data ()); }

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

    /** Start a key or an element: write the comma, and a new line. */
    void
    startItem (bool first)
    {
        reserve (1);
        if (!first)
        {
            add (',');
        }
        if (m_indent != 0)
        {
            startLine ();
        }
    }

    void
    startLine ()
    {
        reserve (1);
        add ('\n');
        for (std::size_t spaces = m_levels.size () * m_indent; spaces != 0;)
        {
            reserve (1);
            const std::size_t count = (std::min) (spaces, BUFFER_SIZE - m_size);
            std::fill_n (getEnd (), count, static_cast<char_type> (' '));
            m_size += count;
            spaces -= count;
        }
    }

    /** Write what is before a value, and set the state after it. */
    void
    startValue ()
    {
        if (m_state == State::AFTER_KEY)
        {
            m_state = State::NEXT_KEY;
        }
        else if (m_state == State::NEXT_ELEMENT || m_state == State::FIRST_ELEMENT)
        {
            startItem (m_state == State::FIRST_ELEMENT);
            m_state = State::NEXT_ELEMENT;
        }
        else if (m_state == State::ROOT)
        {
            m_state = State::DONE;
        }
        else
        {
            throw JsonException (JsonError::STATE, m_state == State::DONE ? "the document is already complete"
                                                                          : "a value in an object needs a key");
        }
    }

    void
    startStructure (char ch, State state)
    {
        startValue ();
        m_levels.push_back (m_state);
        reserve (1);
        add (ch);
        m_state = state;
    }

    void
    endStructure (char ch, State first, State next, const char* function)
    {
        if (m_state != first && m_state != next)
        {
            throwStateError (function);
        }
        const bool empty = m_state == first;
        m_state = m_levels.back ();
        m_levels.pop_back ();
        if (m_indent != 0 && !empty)
        {
            startLine ();
        }
        reserve (1);
        add (ch);
    }

    void
    writeLiteral (const char* text, std::size_t size)
    {
        reserve (size);
        for (std::size_t i = 0; i < size; ++i)
        {
            add (text[i]);
        }
    }

    template<class ValueAllocator>
    void
    writeNumber (const BasicJsonValue<char_type, ValueAllocator>& value)
    {
        const double number = value.getDouble ();
        if (!value.isIntegralNumber ())
        {
            write (number);
        }
        else if (number == 0 && std::signbit (number))
        {
            startValue ();
            writeLiteral ("-0", 2);
        }
        else if (value.template isInt<std::int64_t> ())
        {
            write (value.template getInt<std::int64_t> ());
        }
        else if (value.template isInt<std::uint64_t> ())
        {
            write (value.template getInt<std::uint64_t> ());
        }
        else
        {
            // It was too large for an integer.
            checkFinite (number);
            startValue ();
            reserve (NumberFormatter::MAX_INTEGER_SIZE);
            setEnd (NumberFormatter::formatInteger (number, getEnd ()));
        }
    }

    void
    writeString (const string_ref_type& text)
    {
        const char_type* pos = text.begin ();
        const char_type* const end = text.end ();
        reserve (1);
        add ('"');
        while (true)
        {
            const char_type* const next = findStringEnd (pos, end);
            writeText (pos, static_cast<std::size_t> (next - pos));
            if (next == end)
            {
                break;
            }
            writeEscape (static_cast<unsigned int> (*next));
            pos = next + 1;
        }
        reserve (1);
        add ('"');
    }

    /** Write characters that do not need escapes. */
    void
    writeText (const char_type* text, std::size_t size)
    {
        if (BUFFER_SIZE - m_size < size)
        {
            flush ();
            if (size >= BUFFER_SIZE)
            {
                m_output.write (text, size);
                return;
            }
        }
        if (size != 0)
        {
            std::memcpy (getEnd (), text, size * sizeof (char_type));
            m_size += size;
        }
    }

    void
    writeEscape (unsigned int ch)
    {
        static const char shortEscapes[] = "btn\0fr";       // from 8 on
        static const char hexDigits[] = "0123456789abcdef";

        reserve (6);
        add ('\\');
        if (ch >= 0x20)
        {
            add (static_cast<char> (ch));
        }
        else if (ch >= 8 && ch <= 13 && ch != 11)
        {
            add (shortEscapes[ch - 8]);
        }
        else
        {
            add ('u');
            add ('0');
            add ('0');
            add (hexDigits[ch >> 4]);
            add (hexDigits[ch & 15]);
        }
    }

    static void
    checkFinite (double value)
    {
        if (!std::isfinite (value))
        {
            throw JsonException (JsonError::RANGE, "JSON does not have infinity or NaN");
        }
    }

    [[noreturn]] COOKJSON_NOINLINE static void
    throwStateError (const char* function)
    {
        char msg[96];
        std::snprintf (msg, sizeof (msg), "%s cannot be called here", function);
        throw JsonException (JsonError::STATE, msg);
    }

    Output&     m_output;
    std::vector<char_type, RebindAllocator<char_type> > m_buffer;
    // The state after each object and array that is not ended
    std::vector<State, RebindAllocator<State> >         m_levels;
    std::size_t     m_size;         // of the used part of the buffer
    unsigned int    m_indent;
    State           m_state;
};

/**
 * Write a value to a string, as JSON.
 *
 * @param   value
 *          the value.
 * @param   indent
 *          the number of spaces to indent each level with, or 0 to write
 *          everything in one line.
 * @return  a std::string, or a std::u16string for a Utf16JsonValue.
 * @throws  JsonException
 *          with JsonError::RANGE if a number is infinite or not a number.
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
