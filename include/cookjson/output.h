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
#ifndef COOKJSON_OUTPUT_H
#define COOKJSON_OUTPUT_H

#include <cstddef>
#include <cstdio>
#include <exception>
#include <ostream>
#include <string>

#include "exception.h"

/*
 * An output is where JsonWriter writes to.  It has
 *
 *     typedef ... char_type;       // char for UTF-8, or char16_t for UTF-16
 *
 *     // Write characters.  They are only valid during the call.
 *     void write (const char_type* text, std::size_t size);
 *
 * The writer collects small pieces, so an output does not need a buffer.
 */

namespace cookjson
{

/**
 * Writes to the end of a string.
 *
 * @tparam  String
 *          the type of the string, such as std::string or std::u16string.
 * @since   1.0
 */
template<class String>
class BasicStringOutput
{
public:
    /**
     * The character type.
     *
     * @since   1.0
     */
    typedef typename String::value_type char_type;

    /**
     * Constructor.
     *
     * @param   str
     *          the string, which must outlive this object.  Its content is kept.
     * @since   1.0
     */
    explicit BasicStringOutput (String& str) : m_string (str) {}

    /**
     * Write characters.
     *
     * @param   text
     *          the characters.
     * @param   size
     *          the number of characters.
     * @since   1.0
     */
    void write (const char_type* text, std::size_t size) { m_string.append (text, size); }

private:
    String&     m_string;
};

/**
 * Writes UTF-8 to a std::string.
 *
 * @since   1.0
 */
typedef BasicStringOutput<std::string>      StringOutput;

/**
 * Writes UTF-16 to a std::u16string.
 *
 * @since   1.0
 */
typedef BasicStringOutput<std::u16string>   Utf16StringOutput;

/**
 * Writes to a C FILE.  The caller opens and closes the file.
 *
 * Check the result of std::fclose (), since the file has a buffer of its own.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16 in the byte order of the
 *          machine.
 * @since   1.0
 */
template<class Char>
class BasicFileOutput
{
public:
    /**
     * The character type.
     *
     * @since   1.0
     */
    typedef Char    char_type;

    /**
     * Constructor.
     *
     * @param   file
     *          the file, which should be opened in binary mode.
     * @since   1.0
     */
    explicit BasicFileOutput (std::FILE* file) : m_file (file) {}

    /**
     * Write characters.
     *
     * @param   text
     *          the characters.
     * @param   size
     *          the number of characters.
     * @throws  JsonException
     *          with JsonError::IO if this fails.
     * @since   1.0
     */
    void
    write (const Char* text, std::size_t size)
    {
        if (std::fwrite (text, sizeof (Char), size, m_file) != size)
        {
            throw JsonException (JsonError::IO, "cannot write the output file");
        }
    }

private:
    std::FILE*  m_file;
};

/**
 * Writes UTF-8 to a C FILE.
 *
 * @since   1.0
 */
typedef BasicFileOutput<char>       FileOutput;

/**
 * Writes UTF-16 to a C FILE.
 *
 * @since   1.0
 */
typedef BasicFileOutput<char16_t>   Utf16FileOutput;

/**
 * Writes to a std::ostream.
 *
 * Flush or close the stream at the end and check its state, since it can have a
 * buffer of its own.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16 in the byte order of the
 *          machine.
 * @since   1.0
 */
template<class Char>
class BasicStreamOutput
{
public:
    /**
     * The character type.
     *
     * @since   1.0
     */
    typedef Char    char_type;

    /**
     * Constructor.
     *
     * @param   stream
     *          the stream, which should be opened in binary mode.
     * @since   1.0
     */
    explicit BasicStreamOutput (std::ostream& stream) : m_stream (stream) {}

    /**
     * Write characters.
     *
     * @param   text
     *          the characters.
     * @param   size
     *          the number of characters.
     * @throws  JsonException
     *          with JsonError::IO if this fails.
     * @since   1.0
     */
    void
    write (const Char* text, std::size_t size)
    {
        try
        {
            m_stream.write (reinterpret_cast<const char*> (text), static_cast<std::streamsize> (size * sizeof (Char)));
        }
        catch (const std::exception&)     // GCOV_EXCL_BR_LINE: others do not get here
        {
            // With exceptions () of the stream, or of one that is tied to it and
            // is flushed first.  Then the state of this one does not change.
            throw JsonException (JsonError::IO, "cannot write the output stream");
        }
        if (!m_stream)
        {
            throw JsonException (JsonError::IO, "cannot write the output stream");
        }
    }

private:
    std::ostream&   m_stream;
};

/**
 * Writes UTF-8 to a std::ostream.
 *
 * @since   1.0
 */
typedef BasicStreamOutput<char>     StreamOutput;

/**
 * Writes UTF-16 to a std::ostream.
 *
 * @since   1.0
 */
typedef BasicStreamOutput<char16_t> Utf16StreamOutput;

}   // namespace cookjson

#endif  // COOKJSON_OUTPUT_H
