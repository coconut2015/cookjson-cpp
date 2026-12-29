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
#ifndef COOKJSON_EXCEPTION_H
#define COOKJSON_EXCEPTION_H

#include <cstdint>
#include <cstdio>
#include <exception>

namespace cookjson
{

/**
 * A position in the JSON input.  Columns and offsets count the characters of
 * the source: bytes for UTF-8, and 16-bit code units for UTF-16.  Only \\n ends
 * a line.  A byte order mark counts for the offset, but not for the column.
 *
 * @since   1.0
 */
struct Location
{
    std::uint64_t   line;       ///< line number, starting from 1
    std::uint64_t   column;     ///< column number, starting from 1
    std::uint64_t   offset;     ///< offset, starting from 0
};

/**
 * The type of an error reported by JsonException.
 *
 * @since   1.0
 */
enum class JsonError
{
    SYNTAX,         ///< the input is not valid JSON, or a text that was given is not valid
    UNEXPECTED_EOF, ///< the input ended inside of a JSON value
    STATE,          ///< a function was called at the wrong place in the document, or on the wrong type of value
    RANGE,          ///< the number does not fit in the requested type, or in JSON
    IO,             ///< the input could not be read, or the output not written
    DEPTH,          ///< there are too many arrays and objects inside of each other
    NOT_FOUND       ///< an object does not have the key, or an array is not that long
};

/**
 * The exception thrown by this library.  It does not allocate memory.
 *
 * Allocation failures are reported with std::bad_alloc instead.
 *
 * @since   1.0
 */
class JsonException : public std::exception
{
public:
    /**
     * Constructor.
     *
     * @param   error
     *          the type of the error.
     * @param   msg
     *          the error message.
     * @param   location
     *          where the error is.
     * @since   1.0
     */
    JsonException (JsonError error, const char* msg, const Location& location)
    : m_error (error),
      m_location (location)
    {
        std::snprintf (m_msg, sizeof (m_msg), "line %llu, column %llu, offset %llu: %s",
                       static_cast<unsigned long long> (location.line),
                       static_cast<unsigned long long> (location.column),
                       static_cast<unsigned long long> (location.offset),
                       msg);
    }

    /**
     * Constructor for errors that are not related to an input position.
     *
     * @param   error
     *          the type of the error.
     * @param   msg
     *          the error message.
     * @since   1.0
     */
    JsonException (JsonError error, const char* msg)
    : m_error (error),
      m_location ()
    {
        std::snprintf (m_msg, sizeof (m_msg), "%s", msg);
    }

    /**
     * Get the error type.
     *
     * @return  the error type.
     * @since   1.0
     */
    JsonError getError () const { return m_error; }

    /**
     * Get the error location.
     *
     * @return  the error location.  The line number is 0 if the error is not
     *          related to an input position.
     * @since   1.0
     */
    const Location& getLocation () const { return m_location; }

    /**
     * Get the error message, which includes the location.
     *
     * @return  the error message.
     * @since   1.0
     */
    const char* what () const noexcept override { return m_msg; }

private:
    JsonError   m_error;
    Location    m_location;
    char        m_msg[192];
};

}   // namespace cookjson

#endif  // COOKJSON_EXCEPTION_H
