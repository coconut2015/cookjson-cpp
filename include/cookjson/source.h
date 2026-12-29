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
#include <exception>
#include <istream>
#include <memory>

#include "buffer.h"
#include "exception.h"
#include "string.h"

/*
 * A source provides the input of a reader, one chunk at a time.  It can be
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

/**
 * The default buffer size of the sources that need a buffer.
 *
 * @since   1.0
 */
const std::size_t DEFAULT_READ_SIZE = 8192;

/**
 * Reads from memory owned by the caller.  The memory is not copied.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @since   1.0
 */
template<class Char>
class BasicMemorySource
{
public:
    /**
     * The character type of the input.
     *
     * @since   1.0
     */
    typedef Char    char_type;

    /**
     * Constructor.
     *
     * @param   input
     *          the input, which must outlive this source.
     * @since   1.0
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
     * @since   1.0
     */
    BasicMemorySource (const Char* data, std::size_t size)
    : m_input (data, size),
      m_done (false)
    {
    }

    /**
     * Get the next chunk, which is the whole input.
     *
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     * @since   1.0
     */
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

/**
 * Reads UTF-8 from memory.
 *
 * @since   1.0
 */
typedef BasicMemorySource<char>     MemorySource;

/**
 * Reads UTF-16 from memory.
 *
 * @since   1.0
 */
typedef BasicMemorySource<char16_t> Utf16MemorySource;

/**
 * Reads UTF-8 from a C FILE.  The caller opens and closes the file.
 *
 * @tparam  Allocator
 *          the allocator for the read buffer.
 * @since   1.0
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
     * @since   1.0
     */
    explicit FileSource (std::FILE* file,
                         std::size_t bufferSize = DEFAULT_READ_SIZE,
                         const Allocator& allocator = Allocator ())
    : m_buffer (bufferSize, CharAllocator (allocator)),
      m_file (file)
    {
    }

    FileSource (const FileSource&) = delete;
    FileSource& operator= (const FileSource&) = delete;

    /**
     * Get the next chunk.  It is valid until this is called again.
     *
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     * @throws  JsonException
     *          with JsonError::IO if the input cannot be read.
     * @since   1.0
     */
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

    Block<char, CharAllocator>          m_buffer;
    std::FILE*                          m_file;
};

/**
 * Read bytes from a stream.
 *
 * @return  the number of bytes, or 0 at the end of the stream.
 * @throws  JsonException
 *          with JsonError::IO if the stream cannot be read.
 */
inline std::size_t
readStream (std::istream& stream, char* data, std::size_t size)
{
    try
    {
        stream.read (data, static_cast<std::streamsize> (size));
    }
    catch (const std::exception&)     // GCOV_EXCL_BR_LINE: others do not get here
    {
        // With stream.exceptions (), it can throw at an error and at the end.
        // Its state and gcount () are set as without.
    }
    const std::size_t count = static_cast<std::size_t> (stream.gcount ());
    // A stream that could not be opened has failbit without eofbit.
    if (count == 0 && !stream.eof ())
    {
        throw JsonException (JsonError::IO, "cannot read the input stream");
    }
    return count;
}

/**
 * Reads UTF-8 from a std::istream.
 *
 * @tparam  Allocator
 *          the allocator for the read buffer.
 * @since   1.0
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
     * @since   1.0
     */
    explicit StreamSource (std::istream& stream,
                           std::size_t bufferSize = DEFAULT_READ_SIZE,
                           const Allocator& allocator = Allocator ())
    : m_buffer (bufferSize, CharAllocator (allocator)),
      m_stream (stream)
    {
    }

    StreamSource (const StreamSource&) = delete;
    StreamSource& operator= (const StreamSource&) = delete;

    /**
     * Get the next chunk.  It is valid until this is called again.
     *
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     * @throws  JsonException
     *          with JsonError::IO if the input cannot be read.
     * @since   1.0
     */
    bool
    read (const char*& begin, const char*& end)
    {
        const std::size_t size = readStream (m_stream, m_buffer.data (), m_buffer.size ());
        begin = m_buffer.data ();
        end = begin + size;
        return size > 0;
    }

private:
    typedef typename std::allocator_traits<Allocator>::template rebind_alloc<char>  CharAllocator;

    Block<char, CharAllocator>          m_buffer;
    std::istream&                       m_stream;
};

/**
 * Check if UTF-16 is in the other byte order than that of the machine.
 *
 * This works with or without a byte order mark.  JSON starts with an ASCII
 * character, so one byte of the first code unit is 0.
 *
 * @param   first
 *          the first code unit, read in the order of the machine.
 * @return  whether the bytes of the code units have to be swapped.
 */
inline bool
isUtf16Swapped (char16_t first)
{
    return first == 0xfffe || (first & 0xff) == 0;
}

/**
 * The read buffer of the sources that read UTF-16 as bytes.  It puts the bytes
 * of the code units into the order of the machine.
 */
template<class Allocator>
class Utf16ReadBuffer
{
public:
    /** Constructor.  The size is in bytes. */
    Utf16ReadBuffer (std::size_t size, const Allocator& allocator)
    : m_units (size / 2 + (size < 2), UnitAllocator (allocator)),
      m_started (false),
      m_swap (false),
      m_restSize (0),
      m_rest ('\0')
    {
    }

    /** @return  where to write the next bytes. */
    char*
    getSpace ()
    {
        char* const bytes = reinterpret_cast<char*> (m_units.data ());
        bytes[0] = m_rest;      // only used if there is a rest
        return bytes + m_restSize;
    }

    /** @return  how many bytes can be written, which is at least 1. */
    std::size_t getSpaceSize () const { return m_units.size () * 2 - m_restSize; }

    /**
     * Get the chunk with the bytes that were written.
     *
     * @param   size
     *          the number of bytes, or 0 at the end of the input.
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     */
    bool
    read (std::size_t size, const char16_t*& begin, const char16_t*& end)
    {
        if (size == 0)
        {
            if (m_restSize != 0)
            {
                throw JsonException (JsonError::UNEXPECTED_EOF, "the input ends inside of a UTF-16 code unit");
            }
            return false;
        }

        size += m_restSize;
        m_restSize = size % 2;
        m_rest = reinterpret_cast<const char*> (m_units.data ())[size - 1];

        char16_t* const units = m_units.data ();
        const std::size_t count = size / 2;
        if (!m_started && count != 0)
        {
            m_started = true;
            m_swap = isUtf16Swapped (units[0]);
        }
        if (m_swap)
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                units[i] = static_cast<char16_t> ((units[i] << 8) | (units[i] >> 8));
            }
        }
        begin = units;
        end = units + count;
        return true;
    }

private:
    typedef typename std::allocator_traits<Allocator>::template rebind_alloc<char16_t>  UnitAllocator;

    Block<char16_t, UnitAllocator>          m_units;
    bool                                    m_started;
    bool                                    m_swap;
    std::size_t                             m_restSize; // 1 if the last code unit is not complete
    char                                    m_rest;     // its first byte then
};

/**
 * Reads UTF-16 from a C FILE.  The caller opens and closes the file.
 *
 * The file can be little endian or big endian, with or without a byte order
 * mark.
 *
 * @tparam  Allocator
 *          the allocator for the read buffer.
 * @since   1.0
 */
template<class Allocator = std::allocator<char> >
class Utf16FileSource
{
public:
    /**
     * The character type of the input.
     *
     * @since   1.0
     */
    typedef char16_t    char_type;

    /**
     * Constructor.
     *
     * @param   file
     *          the file, which must be opened in binary mode.
     * @param   bufferSize
     *          the size of the read buffer in bytes.
     * @param   allocator
     *          the allocator for the read buffer.
     * @since   1.0
     */
    explicit Utf16FileSource (std::FILE* file,
                              std::size_t bufferSize = DEFAULT_READ_SIZE,
                              const Allocator& allocator = Allocator ())
    : m_buffer (bufferSize, allocator),
      m_file (file)
    {
    }

    Utf16FileSource (const Utf16FileSource&) = delete;
    Utf16FileSource& operator= (const Utf16FileSource&) = delete;

    /**
     * Get the next chunk.  It is valid until this is called again.
     *
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     * @throws  JsonException
     *          with JsonError::IO if the input cannot be read, or with
     *          JsonError::UNEXPECTED_EOF if it ends inside of a code unit.
     * @since   1.0
     */
    bool
    read (const char16_t*& begin, const char16_t*& end)
    {
        const std::size_t size = std::fread (m_buffer.getSpace (), 1, m_buffer.getSpaceSize (), m_file);
        if (size == 0 && std::ferror (m_file))
        {
            throw JsonException (JsonError::IO, "cannot read the input file");
        }
        return m_buffer.read (size, begin, end);
    }

private:
    Utf16ReadBuffer<Allocator>  m_buffer;
    std::FILE*                  m_file;
};

/**
 * Reads UTF-16 from a std::istream, which has the bytes of it.
 *
 * The input can be little endian or big endian, with or without a byte order
 * mark.
 *
 * @tparam  Allocator
 *          the allocator for the read buffer.
 * @since   1.0
 */
template<class Allocator = std::allocator<char> >
class Utf16StreamSource
{
public:
    /**
     * The character type of the input.
     *
     * @since   1.0
     */
    typedef char16_t    char_type;

    /**
     * Constructor.
     *
     * @param   stream
     *          the stream, which must be opened in binary mode.
     * @param   bufferSize
     *          the size of the read buffer in bytes.
     * @param   allocator
     *          the allocator for the read buffer.
     * @since   1.0
     */
    explicit Utf16StreamSource (std::istream& stream,
                                std::size_t bufferSize = DEFAULT_READ_SIZE,
                                const Allocator& allocator = Allocator ())
    : m_buffer (bufferSize, allocator),
      m_stream (stream)
    {
    }

    Utf16StreamSource (const Utf16StreamSource&) = delete;
    Utf16StreamSource& operator= (const Utf16StreamSource&) = delete;

    /**
     * Get the next chunk.  It is valid until this is called again.
     *
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     * @throws  JsonException
     *          with JsonError::IO if the input cannot be read, or with
     *          JsonError::UNEXPECTED_EOF if it ends inside of a code unit.
     * @since   1.0
     */
    bool
    read (const char16_t*& begin, const char16_t*& end)
    {
        char* const space = m_buffer.getSpace ();
        return m_buffer.read (readStream (m_stream, space, m_buffer.getSpaceSize ()), begin, end);
    }

private:
    Utf16ReadBuffer<Allocator>  m_buffer;
    std::istream&               m_stream;
};

}   // namespace cookjson

#endif  // COOKJSON_SOURCE_H
