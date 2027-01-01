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
#ifndef COOKJSON_TRANSCODE_H
#define COOKJSON_TRANSCODE_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#include "buffer.h"
#include "exception.h"
#include "source.h"

namespace cookjson
{

/**
 * The encodings that the bytes of a document can be in.
 *
 * UTF-32 is not supported, since it is not practical.  It is found, so that
 * reading it fails with a clear error, but it cannot be read or written.  If
 * you need it, please raise an issue at
 * https://github.com/coconut2015/cookjson-cpp/issues.
 *
 * @since   1.0
 */
enum class Encoding
{
    UNKNOWN,    ///< not found yet
    UTF8,       ///< UTF-8
    UTF16LE,    ///< UTF-16, little endian
    UTF16BE,    ///< UTF-16, big endian
    UTF32LE,    ///< UTF-32, little endian, which is found but not supported
    UTF32BE     ///< UTF-32, big endian, which is found but not supported
};

/**
 * Converts code points between bytes in an encoding and the characters of the
 * reader and the writer.
 */
class Transcoder
{
public:
    /** @return  the encoding of char16_t in the memory of this machine. */
    static Encoding
    getUtf16Encoding ()
    {
        const char16_t one = 1;
        unsigned char first;
        std::memcpy (&first, &one, 1);
        // Without a branch, which would be taken the same way on a machine.
        static const Encoding encodings[2] = { Encoding::UTF16BE, Encoding::UTF16LE };
        return encodings[first];
    }

    /**
     * Find the encoding of a document from its first bytes.  JSON starts with
     * an ASCII character, so the zeros show the encoding if there is no byte
     * order mark.
     *
     * @param   bytes
     *          the first bytes.
     * @param   size
     *          the number of them, which is 4 unless the document is shorter,
     *          or fewer are enough.
     * @param   bomSize
     *          set to the size of the byte order mark, or 0.
     * @return  the encoding.
     */
    static Encoding
    detect (const unsigned char* bytes, std::size_t size, std::size_t& bomSize)
    {
        const unsigned char b0 = size > 0 ? bytes[0] : 1;
        const unsigned char b1 = size > 1 ? bytes[1] : 1;
        const unsigned char b2 = size > 2 ? bytes[2] : 1;
        const unsigned char b3 = size > 3 ? bytes[3] : 1;
        bomSize = 0;
        if (b0 == 0xef && b1 == 0xbb && b2 == 0xbf)
        {
            bomSize = 3;
            return Encoding::UTF8;
        }
        // UTF-32 is found before UTF-16, since its byte order marks start the
        // same.
        if (b0 == 0 && b1 == 0 && b2 == 0xfe && b3 == 0xff)
        {
            bomSize = 4;
            return Encoding::UTF32BE;
        }
        if (b0 == 0xff && b1 == 0xfe && b2 == 0 && b3 == 0)
        {
            bomSize = 4;
            return Encoding::UTF32LE;
        }
        if (b0 == 0xfe && b1 == 0xff)
        {
            bomSize = 2;
            return Encoding::UTF16BE;
        }
        if (b0 == 0xff && b1 == 0xfe)
        {
            bomSize = 2;
            return Encoding::UTF16LE;
        }
        if (b0 == 0 && b1 == 0 && b2 == 0)
        {
            return Encoding::UTF32BE;
        }
        if (b1 == 0 && b2 == 0 && b3 == 0)
        {
            return Encoding::UTF32LE;
        }
        if (b0 == 0)
        {
            return Encoding::UTF16BE;
        }
        return b1 == 0 ? Encoding::UTF16LE : Encoding::UTF8;
    }

    /**
     * Decode a code point.
     *
     * @param   encoding
     *          the encoding of the bytes.
     * @param   units
     *          true to get single UTF-16 code units, so that surrogates are
     *          not paired or checked.
     * @param   pos
     *          the bytes.
     * @param   end
     *          the end of the bytes.
     * @param   code
     *          set to the code point.
     * @return  the number of bytes of the code point, or 0 if more are needed.
     * @throws  JsonException
     *          with JsonError::SYNTAX if the bytes are not valid, or with
     *          JsonError::STATE if the encoding is not supported.
     */
    static std::size_t
    decode (Encoding encoding, bool units, const unsigned char* pos, const unsigned char* end, std::uint32_t& code)
    {
        const std::size_t available = static_cast<std::size_t> (end - pos);
        switch (encoding)
        {
            case Encoding::UTF8:
                return decodeUtf8 (pos, available, code);
            case Encoding::UTF16LE:
            case Encoding::UTF16BE:
            {
                if (available < 2)
                {
                    return 0;
                }
                const bool big = encoding == Encoding::UTF16BE;
                code = read16 (pos, big);
                if (units || code < 0xd800 || code > 0xdfff)
                {
                    return 2;
                }
                if (code >= 0xdc00)
                {
                    throwInvalid ("UTF-16");
                }
                if (available < 4)
                {
                    return 0;
                }
                const std::uint32_t low = read16 (pos + 2, big);
                if (low < 0xdc00 || low > 0xdfff)
                {
                    throwInvalid ("UTF-16");
                }
                code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                return 4;
            }
            default:
                throwUnsupported (encoding, JsonError::STATE);
        }
    }

    /**
     * Encode a code point as bytes.  There must be space for 4.
     *
     * @return  the end of the bytes.
     * @throws  JsonException
     *          with JsonError::STATE if the encoding is not supported.
     */
    static unsigned char*
    encode (Encoding encoding, std::uint32_t code, unsigned char* out)
    {
        switch (encoding)
        {
            case Encoding::UTF8:
            {
                char* chars = reinterpret_cast<char*> (out);
                return reinterpret_cast<unsigned char*> (encode (code, chars));
            }
            case Encoding::UTF16LE:
            case Encoding::UTF16BE:
            {
                char16_t units[2];
                const std::size_t count = static_cast<std::size_t> (encode (code, units) - units);
                for (std::size_t i = 0; i < count; ++i)
                {
                    out = write16 (units[i], encoding == Encoding::UTF16BE, out);
                }
                return out;
            }
            default:
                throwUnsupported (encoding, JsonError::STATE);
        }
    }

    /**
     * Encode a code point as UTF-8.  There must be space for 4 characters.
     *
     * @return  the end of the characters.
     */
    static char*
    encode (std::uint32_t code, char* out)
    {
        if (code < 0x80)
        {
            *out++ = static_cast<char> (code);
        }
        else if (code < 0x800)
        {
            *out++ = static_cast<char> (0xc0 | (code >> 6));
            *out++ = static_cast<char> (0x80 | (code & 0x3f));
        }
        else if (code < 0x10000)
        {
            *out++ = static_cast<char> (0xe0 | (code >> 12));
            *out++ = static_cast<char> (0x80 | ((code >> 6) & 0x3f));
            *out++ = static_cast<char> (0x80 | (code & 0x3f));
        }
        else
        {
            *out++ = static_cast<char> (0xf0 | (code >> 18));
            *out++ = static_cast<char> (0x80 | ((code >> 12) & 0x3f));
            *out++ = static_cast<char> (0x80 | ((code >> 6) & 0x3f));
            *out++ = static_cast<char> (0x80 | (code & 0x3f));
        }
        return out;
    }

    /**
     * Encode a code point as UTF-16.  There must be space for 2 code units.
     * Code points below 0x10000 are one code unit, also surrogates.
     *
     * @return  the end of the code units.
     */
    static char16_t*
    encode (std::uint32_t code, char16_t* out)
    {
        if (code < 0x10000)
        {
            *out++ = static_cast<char16_t> (code);
        }
        else
        {
            *out++ = static_cast<char16_t> (0xd800 + ((code - 0x10000) >> 10));
            *out++ = static_cast<char16_t> (0xdc00 + ((code - 0x10000) & 0x3ff));
        }
        return out;
    }

    /**
     * Check that an encoding can be read and written.
     *
     * @throws  JsonException
     *          with the error given for UNKNOWN, UTF32LE and UTF32BE.
     */
    static void
    checkSupported (Encoding encoding, JsonError error)
    {
        if (encoding != Encoding::UTF8 && encoding != Encoding::UTF16LE && encoding != Encoding::UTF16BE)
        {
            throwUnsupported (encoding, error);
        }
    }

    [[noreturn]] COOKJSON_NOINLINE static void
    throwUnsupported (Encoding encoding, JsonError error)
    {
        throw JsonException (error, encoding == Encoding::UNKNOWN ? "the encoding is not known"
                                                                  : "UTF-32 is not supported");
    }

    [[noreturn]] COOKJSON_NOINLINE static void
    throwInvalid (const char* encoding)
    {
        char msg[48];
        std::snprintf (msg, sizeof (msg), "the input is not valid %s", encoding);
        throw JsonException (JsonError::SYNTAX, msg);
    }

private:
    static std::size_t
    decodeUtf8 (const unsigned char* pos, std::size_t available, std::uint32_t& code)
    {
        if (available == 0)
        {
            return 0;
        }
        const unsigned char first = pos[0];
        if (first < 0x80)
        {
            code = first;
            return 1;
        }
        if (first < 0xc2 || first > 0xf4)
        {
            throwInvalid ("UTF-8");
        }
        const std::size_t size = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
        code = first & (0xffu >> (size + 1));
        for (std::size_t i = 1; i < size; ++i)
        {
            if (i == available)
            {
                return 0;
            }
            if ((pos[i] & 0xc0) != 0x80)
            {
                throwInvalid ("UTF-8");
            }
            code = (code << 6) | (pos[i] & 0x3f);
            // The second byte shows overlong forms, surrogates and code
            // points that are too large.
            if (i == 1 && ((size == 3 && (code < 0x20 || (code >= 0x360 && code < 0x380))) ||
                           (size == 4 && (code < 0x10 || code >= 0x110))))
            {
                throwInvalid ("UTF-8");
            }
        }
        return size;
    }

    static std::uint32_t
    read16 (const unsigned char* pos, bool big)
    {
        return big ? (static_cast<std::uint32_t> (pos[0]) << 8) | pos[1]
                   : (static_cast<std::uint32_t> (pos[1]) << 8) | pos[0];
    }

    static unsigned char*
    write16 (char16_t unit, bool big, unsigned char* out)
    {
        *out++ = static_cast<unsigned char> (big ? unit >> 8 : unit);
        *out++ = static_cast<unsigned char> (big ? unit : unit >> 8);
        return out;
    }
};

/**
 * Reads JSON in UTF-8 or UTF-16 from a source of bytes, and gives it to the
 * reader as UTF-8 or UTF-16.
 *
 * The encoding is UTF-8, or UTF-16 little or big endian.  It is found
 * from the byte order mark, or from the zeros in the first bytes if there is
 * none, since JSON starts with an ASCII character.  The byte order mark is
 * not passed on.
 *
 * UTF-8 to UTF-8 is passed on as it is, and UTF-16 to UTF-16 only gets the
 * order of its bytes changed.  These are not checked, as with other sources.
 * Text that has to be converted has to be valid.
 *
 * Columns and offsets of the reader count the characters that it gets, so the
 * byte order mark does not count.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  ByteSource
 *          a source of bytes, such as FileSource<>, StreamSource<> or
 *          MemorySource.
 * @tparam  Allocator
 *          the allocator for the buffer.
 * @since   1.0
 */
template<class Char, class ByteSource, class Allocator = std::allocator<char> >
class BasicAutoSource
{
public:
    static_assert (sizeof (Char) == 1 || sizeof (Char) == 2, "the characters must be UTF-8 or UTF-16");

    /**
     * The character type for the reader.
     *
     * @since   1.0
     */
    typedef Char    char_type;

    /**
     * Constructor.
     *
     * @param   source
     *          the source of the bytes, which must outlive this one.
     * @param   bufferSize
     *          the number of characters to convert at a time.
     * @param   allocator
     *          the allocator for the buffer.
     * @since   1.0
     */
    explicit BasicAutoSource (ByteSource& source,
                              std::size_t bufferSize = DEFAULT_READ_SIZE,
                              const Allocator& allocator = Allocator ())
    : m_source (source),
      m_buffer (bufferSize < 16 ? 16 : bufferSize, CharAllocator (allocator)),
      m_pos (nullptr),
      m_end (nullptr),
      m_savedPos (nullptr),
      m_savedEnd (nullptr),
      m_encoding (Encoding::UNKNOWN),
      m_started (false),
      m_eof (false),
      m_passOn (false),
      m_units (false),
      m_headSize (0),
      m_restSize (0)
    {
    }

    BasicAutoSource (const BasicAutoSource&) = delete;
    BasicAutoSource& operator= (const BasicAutoSource&) = delete;

    /**
     * Get the encoding of the input.
     *
     * @return  the encoding, which is known after the first read () that does
     *          not fail.  It is UNKNOWN before.
     * @since   1.0
     */
    Encoding getEncoding () const { return m_encoding; }

    /**
     * Get the next chunk.  It is valid until this is called again.
     *
     * @param   begin
     *          set to the start of the chunk.
     * @param   end
     *          set to the end of the chunk.
     * @return  false at the end of the input.
     * @throws  JsonException
     *          with JsonError::SYNTAX if the input is UTF-32 or text that has
     *          to be converted is not valid, with JsonError::UNEXPECTED_EOF if
     *          the input ends inside of a character, or what the source of
     *          bytes throws.
     * @since   1.0
     */
    bool
    read (const Char*& begin, const Char*& end)
    {
        if (!m_started)
        {
            start ();
        }
        // Every time, so that the next read () throws again.
        Transcoder::checkSupported (m_encoding, JsonError::SYNTAX);
        if (m_passOn)
        {
            if (m_pos == m_end && !fetch ())
            {
                return false;
            }
            begin = reinterpret_cast<const Char*> (m_pos);
            end = reinterpret_cast<const Char*> (m_end);
            m_pos = m_end;
            return true;
        }

        Char* const first = m_buffer.data ();
        Char* const last = first + m_buffer.size () - 4;
        Char* out = first;
        try
        {
            while (out <= last)
            {
                // Text that is converted is given to the reader before more is
                // read, since the reader may not need more, and the source may
                // have to wait for it.
                if (m_pos == m_end && (out != first || !fetch ()))
                {
                    if (out == first && m_restSize != 0)
                    {
                        throw JsonException (JsonError::UNEXPECTED_EOF, "the input ends inside of a character");
                    }
                    break;
                }
                std::uint32_t code;
                if (m_restSize != 0)
                {
                    // Complete the character at the end of the last chunk.  The
                    // byte counts only once it is decoded, so that after an
                    // exception the next read () throws it again.  4 bytes are
                    // always enough to decode.
                    m_rest[m_restSize] = *m_pos;
                    const std::size_t restSize = m_restSize + 1;
                    const std::size_t decoded = Transcoder::decode (m_encoding, m_units, m_rest, m_rest + restSize, code);
                    ++m_pos;
                    m_restSize = decoded == 0 ? restSize : 0;
                    if (decoded == 0)
                    {
                        continue;
                    }
                }
                else
                {
                    const std::size_t size = Transcoder::decode (m_encoding, m_units, m_pos, m_end, code);
                    if (size == 0)
                    {
                        m_restSize = static_cast<std::size_t> (m_end - m_pos);
                        std::memcpy (m_rest, m_pos, m_restSize);
                        m_pos = m_end;
                        continue;
                    }
                    m_pos += size;
                }
                out = Transcoder::encode (code, out);
            }
        }
        catch (...)
        {
            // The text before the error comes first.  The next read () throws
            // the error again.
            if (out == first)
            {
                throw;
            }
        }
        begin = m_buffer.data ();
        end = out;
        return begin != end;
    }

private:
    typedef typename std::allocator_traits<Allocator>::template rebind_alloc<Char> CharAllocator;

    /** Read the first bytes to find the encoding. */
    void
    start ()
    {
        // If the source throws, the next read () goes on from here.
        while (m_headSize < 4 && fetch ())
        {
            while (m_headSize < 4 && m_pos != m_end)
            {
                m_head[m_headSize++] = *m_pos++;
            }
            if (isEncodingCertain ())
            {
                break;
            }
        }
        m_started = true;
        // The rest of the last chunk comes after the first bytes.
        m_savedPos = m_pos;
        m_savedEnd = m_end;

        std::size_t bomSize;
        m_encoding = Transcoder::detect (m_head, m_headSize, bomSize);
        m_pos = m_head + bomSize;
        m_end = m_head + m_headSize;
        const bool utf16 = m_encoding != Encoding::UTF8;
        m_passOn = m_encoding == Encoding::UTF8 && sizeof (Char) == 1;
        m_units = utf16 && sizeof (Char) == 2;
    }

    /**
     * Check if more bytes cannot change the encoding.  Then they are not read
     * yet, since the source may have to wait for them, such as after [].
     */
    bool
    isEncodingCertain () const
    {
        if (m_headSize < 2 || m_head[0] >= 0x80)
        {
            return false;       // It can be a byte order mark.
        }
        // UTF-8 or UTF-16BE, or UTF-16LE
        return m_head[1] != 0 || (m_headSize > 2 && m_head[0] != 0 && m_head[2] != 0);
    }

    /** Get the next chunk of bytes that is not empty. */
    bool
    fetch ()
    {
        if (m_savedPos != m_savedEnd)
        {
            m_pos = m_savedPos;
            m_end = m_savedEnd;
            m_savedPos = m_savedEnd;
            return true;
        }
        const char* begin;
        const char* end;
        while (!m_eof)
        {
            if (!m_source.read (begin, end))
            {
                m_eof = true;
            }
            else if (begin != end)
            {
                m_pos = reinterpret_cast<const unsigned char*> (begin);
                m_end = reinterpret_cast<const unsigned char*> (end);
                return true;
            }
        }
        return false;
    }

    ByteSource&                         m_source;
    Block<Char, CharAllocator>          m_buffer;
    const unsigned char*    m_pos;          // the bytes that are not read yet
    const unsigned char*    m_end;
    const unsigned char*    m_savedPos;     // the rest of a chunk, after m_head
    const unsigned char*    m_savedEnd;
    Encoding                m_encoding;
    bool                    m_started;
    bool                    m_eof;
    bool                    m_passOn;       // UTF-8 to UTF-8
    bool                    m_units;        // UTF-16 to UTF-16
    unsigned char           m_head[4];      // the first bytes
    unsigned char           m_rest[4];      // a character that is not complete
    std::size_t             m_headSize;
    std::size_t             m_restSize;
};

/**
 * Reads JSON in UTF-8 or UTF-16 from a source of bytes, as UTF-8.
 *
 * @since   1.0
 */
template<class ByteSource, class Allocator = std::allocator<char> >
using AutoSource = BasicAutoSource<char, ByteSource, Allocator>;

/**
 * Reads JSON in UTF-8 or UTF-16 from a source of bytes, as UTF-16.
 *
 * @since   1.0
 */
template<class ByteSource, class Allocator = std::allocator<char> >
using Utf16AutoSource = BasicAutoSource<char16_t, ByteSource, Allocator>;

/**
 * Writes the UTF-8 or UTF-16 of the writer to an output of bytes, in UTF-8 or
 * UTF-16 of either byte order.
 *
 * With the writeBOM argument of the writer, the document starts with the byte
 * order mark of the encoding.  The text has to be valid if it is converted.
 * UTF-16 to UTF-16 only gets the order of its bytes changed.
 *
 * @tparam  Char
 *          char for a writer of UTF-8, or char16_t for UTF-16.
 * @tparam  ByteOutput
 *          an output of bytes, such as StringOutput, FileOutput or
 *          StreamOutput.
 * @since   1.0
 */
template<class Char, class ByteOutput>
class BasicEncodedOutput
{
public:
    static_assert (sizeof (Char) == 1 || sizeof (Char) == 2, "the characters must be UTF-8 or UTF-16");

    /**
     * The character type of the writer.
     *
     * @since   1.0
     */
    typedef Char    char_type;

    /**
     * Constructor.
     *
     * @param   output
     *          the output of the bytes, which must outlive this one.
     * @param   encoding
     *          the encoding to write.
     * @throws  JsonException
     *          with JsonError::STATE if the encoding is UNKNOWN, UTF32LE or
     *          UTF32BE.
     * @since   1.0
     */
    BasicEncodedOutput (ByteOutput& output, Encoding encoding)
    : m_output (output),
      m_encoding (encoding),
      m_from (sizeof (Char) == 1 ? Encoding::UTF8 : Transcoder::getUtf16Encoding ()),
      m_units (sizeof (Char) == 2 && (encoding == Encoding::UTF16LE || encoding == Encoding::UTF16BE)),
      m_restSize (0)
    {
        Transcoder::checkSupported (encoding, JsonError::STATE);
    }

    BasicEncodedOutput (const BasicEncodedOutput&) = delete;
    BasicEncodedOutput& operator= (const BasicEncodedOutput&) = delete;

    /**
     * Get the encoding that is written.
     *
     * @return  the encoding.
     * @since   1.0
     */
    Encoding getEncoding () const { return m_encoding; }

    /**
     * Write text.  A character that is not complete at its end is written
     * with the next text.  If no text follows, it is not written.  A
     * JsonWriter always ends with an ASCII character, so this happens only
     * with other text.
     *
     * @param   text
     *          the text.
     * @param   size
     *          the number of characters.
     * @throws  JsonException
     *          with JsonError::SYNTAX if text that has to be converted is not
     *          valid, or what the output of bytes throws.
     * @since   1.0
     */
    void
    write (const Char* text, std::size_t size)
    {
        const unsigned char* pos = reinterpret_cast<const unsigned char*> (text);
        const unsigned char* const end = pos + size * sizeof (Char);
        // There is never a character to complete when nothing is converted.
        if (m_encoding == m_from)
        {
            m_output.write (reinterpret_cast<const char*> (pos), size * sizeof (Char));
            return;
        }

        unsigned char bytes[1024];
        unsigned char* out = bytes;
        while (pos != end)
        {
            if (out > bytes + sizeof (bytes) - 4)
            {
                m_output.write (reinterpret_cast<const char*> (bytes), static_cast<std::size_t> (out - bytes));
                out = bytes;
            }
            std::uint32_t code;
            if (m_restSize != 0)
            {
                // As in BasicAutoSource, the byte counts once it is decoded.
                m_rest[m_restSize] = *pos;
                const std::size_t restSize = m_restSize + 1;
                const std::size_t decoded = Transcoder::decode (m_from, m_units, m_rest, m_rest + restSize, code);
                ++pos;
                m_restSize = decoded == 0 ? restSize : 0;
                if (decoded == 0)
                {
                    continue;
                }
            }
            else
            {
                const std::size_t count = Transcoder::decode (m_from, m_units, pos, end, code);
                if (count == 0)
                {
                    m_restSize = static_cast<std::size_t> (end - pos);
                    std::memcpy (m_rest, pos, m_restSize);
                    break;
                }
                pos += count;
            }
            out = Transcoder::encode (m_encoding, code, out);
        }
        m_output.write (reinterpret_cast<const char*> (bytes), static_cast<std::size_t> (out - bytes));
    }

private:
    ByteOutput&     m_output;
    Encoding        m_encoding;
    Encoding        m_from;         // the encoding of Char
    bool            m_units;        // UTF-16 to UTF-16
    unsigned char   m_rest[4];      // a character that is not complete
    std::size_t     m_restSize;
};

/**
 * Writes the UTF-8 of the writer as UTF-8 or UTF-16.
 *
 * @since   1.0
 */
template<class ByteOutput>
using EncodedOutput = BasicEncodedOutput<char, ByteOutput>;

/**
 * Writes the UTF-16 of the writer as UTF-8 or UTF-16.
 *
 * @since   1.0
 */
template<class ByteOutput>
using Utf16EncodedOutput = BasicEncodedOutput<char16_t, ByteOutput>;

}   // namespace cookjson

#endif  // COOKJSON_TRANSCODE_H
