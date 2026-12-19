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

#include <cookmem.h>

#include "buffer.h"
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
 */
namespace cookjson
{

/** The default buffer size of the sources that need a buffer. */
const std::size_t DEFAULT_READ_SIZE = 8192;

/**
 * Reads from memory owned by the caller.  The memory is not copied.
 */
class MemorySource
{
public:
    /**
     * Constructor.
     *
     * @param   input
     *          the UTF-8 input, which must outlive this source.
     */
    explicit MemorySource (const StringRef& input)
    : m_input (input),
      m_done (false)
    {
    }

    /**
     * Constructor.
     *
     * @param   data
     *          the UTF-8 input, which must outlive this source.
     * @param   size
     *          the number of bytes.
     */
    MemorySource (const char* data, std::size_t size)
    : m_input (data, size),
      m_done (false)
    {
    }

    /** Get the next chunk. */
    bool
    read (const char*& begin, const char*& end)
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
    StringRef   m_input;
    bool        m_done;
};

/**
 * Reads from a C FILE.  The caller opens and closes the file.
 */
template<class MemCtx = cookmem::CachedMemContext<> >
class FileSource
{
public:
    /**
     * Constructor.
     *
     * @param   memCtx
     *          the memory context for the read buffer.
     * @param   file
     *          the file, which should be opened in binary mode.
     * @param   bufferSize
     *          the size of the read buffer.  It must not be 0.
     */
    FileSource (MemCtx& memCtx, std::FILE* file, std::size_t bufferSize = DEFAULT_READ_SIZE)
    : m_buffer (memCtx),
      m_file (file),
      m_bufferSize (bufferSize)
    {
        m_buffer.reserve (bufferSize);
    }

    /** Get the next chunk. */
    bool
    read (const char*& begin, const char*& end)
    {
        const std::size_t size = std::fread (m_buffer.data (), 1, m_bufferSize, m_file);
        if (size == 0 && std::ferror (m_file))
        {
            throw JsonException (JsonError::IO, "cannot read the input file");
        }
        begin = m_buffer.data ();
        end = begin + size;
        return size > 0;
    }

private:
    Buffer<MemCtx>  m_buffer;
    std::FILE*      m_file;
    std::size_t     m_bufferSize;
};

/**
 * Reads from a std::istream.
 */
template<class MemCtx = cookmem::CachedMemContext<> >
class StreamSource
{
public:
    /**
     * Constructor.
     *
     * @param   memCtx
     *          the memory context for the read buffer.
     * @param   stream
     *          the stream, which should be opened in binary mode.
     * @param   bufferSize
     *          the size of the read buffer.  It must not be 0.
     */
    StreamSource (MemCtx& memCtx, std::istream& stream, std::size_t bufferSize = DEFAULT_READ_SIZE)
    : m_buffer (memCtx),
      m_stream (stream),
      m_bufferSize (bufferSize)
    {
        m_buffer.reserve (bufferSize);
    }

    /** Get the next chunk. */
    bool
    read (const char*& begin, const char*& end)
    {
        m_stream.read (m_buffer.data (), static_cast<std::streamsize> (m_bufferSize));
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
    Buffer<MemCtx>  m_buffer;
    std::istream&   m_stream;
    std::size_t     m_bufferSize;
};

}   // namespace cookjson

#endif  // COOKJSON_SOURCE_H
