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
#ifndef COOKJSON_SOURCE_H
#define COOKJSON_SOURCE_H

#include <cstddef>
#include <cstdio>
#include <istream>
#include <memory>
#include <vector>

#include "exception.h"
#include "string.h"

/*
 * A source provides the input of a parser, one chunk at a time.  It can be
 * any class with this function:
 *
 *     bool read (const char*& begin, const char*& end);
 *
 * It sets begin and end to the next chunk and returns true, or returns false
 * at the end of the input.  A chunk only has to stay valid until the next
 * read () call, and can have any size.
 *
 * A source of UTF-16 has char16_t instead of char in read (), and declares it:
 *
 *     typedef char16_t char_type;
 *
 * The code units are in the byte order of the machine.
 */
namespace cookjson
{

/** The default buffer size of the sources that need a buffer. */
const std::size_t DEFAULT_READ_SIZE = 8192;

/**
 * Reads from memory owned by the caller.  The memory is not copied.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 */
template<class Char>
class BasicMemorySource
{
public:
    /** The character type of the input. */
    typedef Char    char_type;

    /**
     * Constructor.
     *
     * @param   input
     *          the input, which must outlive this source.
     */
    explicit BasicMemorySource (const BasicStringRef<Char>& input)
    : m_input (input),
      m_done (false)
    {
    }

    /**
     * Constructor.
     *
     * @param   data
     *          the input, which must outlive this source.
     * @param   size
     *          the number of characters.
     */
    BasicMemorySource (const Char* data, std::size_t size)
    : m_input (data, size),
      m_done (false)
    {
    }

    /** Get the next chunk. */
    bool
    read (const Char*& begin, const Char*& end)
    {
        if (m_done)
        {
            return false;
        }
        m_done = true;
        begin = m_input.begin ();
        end = m_input.end ();
        return true;
    }

private:
    BasicStringRef<Char>    m_input;
    bool                    m_done;
};

/** Reads UTF-8 from memory. */
typedef BasicMemorySource<char>     MemorySource;
/** Reads UTF-16 from memory. */
typedef BasicMemorySource<char16_t> Utf16MemorySource;

/**
 * Reads UTF-8 from a C FILE.  The caller opens and closes the file.
 *
 * @tparam  Allocator
 *          the allocator for the read buffer.
 */
template<class Allocator = std::allocator<char> >
class FileSource
{
public:
    /**
     * Constructor.
     *
     * @param   file
     *          the file, which should be opened in binary mode.
     * @param   bufferSize
     *          the size of the read buffer.  It must not be 0.
     * @param   allocator
     *          the allocator for the read buffer.
     */
    explicit FileSource (std::FILE* file,
                         std::size_t bufferSize = DEFAULT_READ_SIZE,
                         const Allocator& allocator = Allocator ())
    : m_buffer (bufferSize, '\0', CharAllocator (allocator)),
      m_file (file)
    {
    }

    FileSource (const FileSource&) = delete;
    FileSource& operator= (const FileSource&) = delete;

    /** Get the next chunk. */
    bool
    read (const char*& begin, const char*& end)
    {
        const std::size_t size = std::fread (m_buffer.data (), 1, m_buffer.size (), m_file);
        if (size == 0 && std::ferror (m_file))
        {
            throw JsonException (JsonError::IO, "cannot read the input file");
        }
        begin = m_buffer.data ();
        end = begin + size;
        return size > 0;
    }

private:
    typedef typename std::allocator_traits<Allocator>::template rebind_alloc<char>  CharAllocator;

    std::vector<char, CharAllocator>    m_buffer;
    std::FILE*                          m_file;
};

/**
 * Reads UTF-8 from a std::istream.
 *
 * @tparam  Allocator
 *          the allocator for the read buffer.
 */
template<class Allocator = std::allocator<char> >
class StreamSource
{
public:
    /**
     * Constructor.
     *
     * @param   stream
     *          the stream, which should be opened in binary mode.
     * @param   bufferSize
     *          the size of the read buffer.  It must not be 0.
     * @param   allocator
     *          the allocator for the read buffer.
     */
    explicit StreamSource (std::istream& stream,
                           std::size_t bufferSize = DEFAULT_READ_SIZE,
                           const Allocator& allocator = Allocator ())
    : m_buffer (bufferSize, '\0', CharAllocator (allocator)),
      m_stream (stream)
    {
    }

    StreamSource (const StreamSource&) = delete;
    StreamSource& operator= (const StreamSource&) = delete;

    /** Get the next chunk. */
    bool
    read (const char*& begin, const char*& end)
    {
        m_stream.read (m_buffer.data (), static_cast<std::streamsize> (m_buffer.size ()));
        const std::size_t size = static_cast<std::size_t> (m_stream.gcount ());
        // A stream that could not be opened has failbit without eofbit.
        if (size == 0 && !m_stream.eof ())
        {
            throw JsonException (JsonError::IO, "cannot read the input stream");
        }
        begin = m_buffer.data ();
        end = begin + size;
        return size > 0;
    }

private:
    typedef typename std::allocator_traits<Allocator>::template rebind_alloc<char>  CharAllocator;

    std::vector<char, CharAllocator>    m_buffer;
    std::istream&                       m_stream;
};

}   // namespace cookjson

#endif  // COOKJSON_SOURCE_H
