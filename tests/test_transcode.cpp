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
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <cookjson.h>

#include "unittest.h"

using cookjson::AutoSource;
using cookjson::Encoding;
using cookjson::JsonError;
using cookjson::JsonException;
using cookjson::JsonReader;
using cookjson::JsonValue;
using cookjson::JsonWriter;
using cookjson::StringOutput;
using cookjson::Utf16AutoSource;

static const Encoding ENCODINGS[] =
{
    Encoding::UTF8, Encoding::UTF16LE, Encoding::UTF16BE
};

// Gives bytes in chunks of a size, as a file would.
class ChunkSource
{
public:
    ChunkSource (const std::string& bytes, std::size_t size, bool empty = false)
    : m_bytes (bytes), m_pos (0), m_size (size), m_empty (empty), m_count (0)
    {
    }

    bool
    read (const char*& begin, const char*& end)
    {
        // Every other chunk is empty if asked, as a source can give them.
        if (m_empty && m_count++ % 2 == 0)
        {
            begin = end = m_bytes.data () + m_pos;
            return true;
        }
        const std::size_t size = std::min (m_size, m_bytes.size () - m_pos);
        begin = m_bytes.data () + m_pos;
        end = begin + size;
        m_pos += size;
        return size != 0;
    }

private:
    const std::string&  m_bytes;
    std::size_t         m_pos;
    std::size_t         m_size;
    bool                m_empty;
    std::size_t         m_count;
};

// Encode code points without the library, to test it.
static std::string
encode (const std::u32string& text, Encoding encoding, bool bom)
{
    std::u32string codes = text;
    if (bom)
    {
        codes.insert (codes.begin (), 0xfeff);
    }
    std::string bytes;
    const auto put = [&bytes] (std::uint32_t value, int size, bool big)
    {
        for (int i = 0; i < size; ++i)
        {
            const int shift = big ? 8 * (size - 1 - i) : 8 * i;
            bytes.push_back (static_cast<char> ((value >> shift) & 0xff));
        }
    };
    for (const char32_t code : codes)
    {
        switch (encoding)
        {
            case Encoding::UTF8:
                if (code < 0x80)
                {
                    put (code, 1, true);
                }
                else if (code < 0x800)
                {
                    put (0xc0 | (code >> 6), 1, true);
                    put (0x80 | (code & 0x3f), 1, true);
                }
                else if (code < 0x10000)
                {
                    put (0xe0 | (code >> 12), 1, true);
                    put (0x80 | ((code >> 6) & 0x3f), 1, true);
                    put (0x80 | (code & 0x3f), 1, true);
                }
                else
                {
                    put (0xf0 | (code >> 18), 1, true);
                    put (0x80 | ((code >> 12) & 0x3f), 1, true);
                    put (0x80 | ((code >> 6) & 0x3f), 1, true);
                    put (0x80 | (code & 0x3f), 1, true);
                }
                break;
            case Encoding::UTF16LE:
            case Encoding::UTF16BE:
                if (code < 0x10000)
                {
                    put (code, 2, encoding == Encoding::UTF16BE);
                }
                else
                {
                    put (0xd800 + ((code - 0x10000) >> 10), 2, encoding == Encoding::UTF16BE);
                    put (0xdc00 + ((code - 0x10000) & 0x3ff), 2, encoding == Encoding::UTF16BE);
                }
                break;
            default:
                ASSERT_TRUE (false);        // not supported
        }
    }
    return bytes;
}

// Read all characters from a source.
template<class Source>
static std::basic_string<typename Source::char_type>
readAll (Source& source)
{
    std::basic_string<typename Source::char_type> text;
    const typename Source::char_type* begin;
    const typename Source::char_type* end;
    while (source.read (begin, end))
    {
        ASSERT_TRUE (begin != end);
        text.append (begin, end);
    }
    ASSERT_TRUE (!source.read (begin, end));
    return text;
}

// Convert bytes in every chunk size, and check the result and the encoding.
static void
checkRead (const std::string& bytes, Encoding encoding, const std::string& utf8)
{
    const std::u16string utf16 = cookjson::toUtf16 (utf8);
    for (const std::size_t chunk : std::initializer_list<std::size_t> { 1, 2, 3, 4, 5, 7, 9, 1000000 })
    {
        for (const std::size_t buffer : std::initializer_list<std::size_t> { 1, 17, 8192 })
        {
            ChunkSource bytes8 (bytes, chunk);
            AutoSource<ChunkSource> source8 (bytes8, buffer);
            ASSERT_EQ (readAll (source8), utf8);
            ASSERT_TRUE (source8.getEncoding () == encoding);

            ChunkSource bytes16 (bytes, chunk, chunk == 3);
            Utf16AutoSource<ChunkSource> source16 (bytes16, buffer);
            ASSERT_TRUE (readAll (source16) == utf16);
            ASSERT_TRUE (source16.getEncoding () == encoding);
        }
    }
}

// Get the error of a function, or NONE.
template<class Function>
static int
getError (Function function)
{
    try
    {
        function ();
    }
    catch (const JsonException& ex)
    {
        return static_cast<int> (ex.getError ());
    }
    return -1;
}

template<class Char>
static int
readError (const std::string& bytes)
{
    int errors[2];
    for (int i = 0; i < 2; ++i)
    {
        errors[i] = getError ([&]
        {
            ChunkSource chunks (bytes, i == 0 ? 1 : 1000);
            cookjson::BasicAutoSource<Char, ChunkSource> source (chunks);
            readAll (source);
        });
    }
    ASSERT_EQ (errors[0], errors[1]);
    return errors[0];
}

static const int SYNTAX = static_cast<int> (JsonError::SYNTAX);
static const int STATE = static_cast<int> (JsonError::STATE);
static const int EOF_ERROR = static_cast<int> (JsonError::UNEXPECTED_EOF);

static void
testRead ()
{
    const std::u32string json = U"{\"caf\u00e9\": [\"\u4e2d \U0001f600 \U0010ffff\", 1, true, null]}";
    const std::string utf8 = encode (json, Encoding::UTF8, false);
    for (const Encoding encoding : ENCODINGS)
    {
        for (const bool bom : { false, true })
        {
            checkRead (encode (json, encoding, bom), encoding, utf8);
        }
    }

    // short documents
    for (const Encoding encoding : ENCODINGS)
    {
        checkRead (encode (U"1", encoding, false), encoding, "1");
        checkRead (encode (U" 1", encoding, false), encoding, " 1");
        checkRead (encode (U"", encoding, true), encoding, "");
    }
    checkRead ("", Encoding::UTF8, "");

    // The first bytes that are almost those of a byte order mark
    const struct { const char* bytes; std::size_t size; Encoding encoding; std::size_t bomSize; } heads[] =
    {
        { "\xef\xbb\xbf", 3, Encoding::UTF8, 3 },
        { "\xef\xbb\x22", 3, Encoding::UTF8, 0 },
        { "\xef\x22", 2, Encoding::UTF8, 0 },
        { "\xfe\xff", 2, Encoding::UTF16BE, 2 },
        { "\xfe\x22", 2, Encoding::UTF8, 0 },
        { "\xff\xfe", 2, Encoding::UTF16LE, 2 },
        { "\xff\x22", 2, Encoding::UTF8, 0 },
        { "\0\x22", 2, Encoding::UTF16BE, 0 },
        { "\x22\0", 2, Encoding::UTF16LE, 0 },
        { "\x22", 1, Encoding::UTF8, 0 },
        { "", 0, Encoding::UTF8, 0 },
        // UTF-32 is found, but not supported.
        { "\0\0\xfe\xff", 4, Encoding::UTF32BE, 4 },
        { "\0\0\xfe\0", 4, Encoding::UTF16BE, 0 },
        { "\0\0\0\x22", 4, Encoding::UTF32BE, 0 },
        { "\0\0\x22\0", 4, Encoding::UTF16BE, 0 },
        { "\xff\xfe\0\0", 4, Encoding::UTF32LE, 4 },
        { "\xff\xfe\0\x22", 4, Encoding::UTF16LE, 2 },
        { "\xff\xfe\x22\0", 4, Encoding::UTF16LE, 2 },
        { "\x22\0\0\0", 4, Encoding::UTF32LE, 0 },
        { "\x22\0\x22\0", 4, Encoding::UTF16LE, 0 },
    };
    for (const auto& head : heads)
    {
        std::size_t bomSize = 99;
        const Encoding encoding = cookjson::Transcoder::detect (reinterpret_cast<const unsigned char*> (head.bytes),
                                                                head.size, bomSize);
        ASSERT_TRUE (encoding == head.encoding);
        ASSERT_EQ (bomSize, head.bomSize);
    }

    // Nothing to decode
    std::uint32_t code;
    const unsigned char none[1] = { 0 };
    ASSERT_EQ (cookjson::Transcoder::decode (Encoding::UTF8, false, none, none, code), 0u);
    checkRead ("\n", Encoding::UTF8, "\n");

    // A long text, with a small buffer, is read in parts.
    std::u32string longText = U"\"";
    for (int i = 0; i < 3000; ++i)
    {
        longText += U"a\u00e9\u4e2d\U0001f600";
    }
    longText += U"\"";
    const std::string longUtf8 = encode (longText, Encoding::UTF8, false);
    for (const Encoding encoding : ENCODINGS)
    {
        checkRead (encode (longText, encoding, true), encoding, longUtf8);
    }
}

static void
testInvalid ()
{
    // UTF-8 is passed on to UTF-8, but has to be valid for UTF-16.
    for (const char* bytes : { "\"\x80\"", "\"\xc0\x80\"", "\"\xc1\xbf\"", "\"\xe0\x80\x80\"", "\"\xe0\x9f\xbf\"",
                               "\"\xed\xa0\x80\"", "\"\xed\xbf\xbf\"", "\"\xf0\x80\x80\x80\"", "\"\xf0\x8f\xbf\xbf\"",
                               "\"\xf4\x90\x80\x80\"", "\"\xf5\x80\x80\x80\"", "\"\xff\"", "\"\xe4\xb8\"",
                               "\"\xc3\xc3\"" })
    {
        ASSERT_EQ (readError<char> (bytes), -1);
        ASSERT_EQ (readError<char16_t> (bytes), SYNTAX);
    }
    for (const char* bytes : { "\"\xc2\x80\"", "\"\xe0\xa0\x80\"", "\"\xed\x9f\xbf\"", "\"\xee\x80\x80\"",
                               "\"\xf0\x90\x80\x80\"", "\"\xf4\x8f\xbf\xbf\"" })
    {
        ASSERT_EQ (readError<char16_t> (bytes), -1);
    }
    ASSERT_EQ (readError<char16_t> ("\"\xe4\xb8"), EOF_ERROR);
    ASSERT_EQ (readError<char16_t> ("\"\xf0\x9f\x98"), EOF_ERROR);

    // Unpaired surrogates are passed on to UTF-16, but not converted.
    for (const Encoding encoding : { Encoding::UTF16LE, Encoding::UTF16BE })
    {
        for (const std::u32string text : { U"\"\xd800\"", U"\"\xdc00\"", U"\"\xd800\xd800\"", U"\"\xd800\xe000\"",
                                           U"\"\xd800" })
        {
            const std::string bytes = encode (text, encoding, false);
            ASSERT_EQ (readError<char16_t> (bytes), -1);
            ASSERT_EQ (readError<char> (bytes), text.size () == 2 ? EOF_ERROR : SYNTAX);
        }
        // The input ends inside of a code unit.
        ASSERT_EQ (readError<char16_t> (encode (U"\"", encoding, false) + "\""), EOF_ERROR);
        ASSERT_EQ (readError<char> (encode (U"\"", encoding, false) + "\""), EOF_ERROR);
    }

    // Reading again after an error in a split character throws it again.
    const std::string split = "[1234\xe2" + std::string (12, 'A');
    ChunkSource chunks (split, 1);
    cookjson::Utf16AutoSource<ChunkSource> source (chunks);
    for (int i = 0; i < 8; ++i)
    {
        ASSERT_EQ (getError ([&] { readAll (source); }), SYNTAX);
    }
}

// Reading UTF-32 fails, also when it is tried again.
template<class Char>
static void
checkUtf32 (const std::string& bytes, Encoding encoding)
{
    for (const std::size_t chunk : std::initializer_list<std::size_t> { 1, 3, 1000 })
    {
        ChunkSource chunks (bytes, chunk);
        cookjson::BasicAutoSource<Char, ChunkSource> source (chunks);
        ASSERT_TRUE (source.getEncoding () == Encoding::UNKNOWN);
        const Char* begin;
        const Char* end;
        for (int i = 0; i < 2; ++i)
        {
            ASSERT_EQ (getError ([&] { source.read (begin, end); }), SYNTAX);
        }
        ASSERT_TRUE (source.getEncoding () == encoding);
    }
}

static void
testUnsupported ()
{
    ASSERT_TRUE (Encoding () == Encoding::UNKNOWN);

    // [1] in UTF-32, with and without a byte order mark
    const std::string big ("\0\0\0[\0\0\0" "1\0\0\0]", 12);
    const std::string little ("[\0\0\0" "1\0\0\0]\0\0\0", 12);
    checkUtf32<char> (big, Encoding::UTF32BE);
    checkUtf32<char16_t> (big, Encoding::UTF32BE);
    checkUtf32<char> (std::string ("\0\0\xfe\xff", 4) + big, Encoding::UTF32BE);
    checkUtf32<char> (little, Encoding::UTF32LE);
    checkUtf32<char16_t> (little, Encoding::UTF32LE);
    checkUtf32<char16_t> (std::string ("\xff\xfe\0\0", 4) + little, Encoding::UTF32LE);

    // It cannot be written, and neither can an encoding that is not known.
    std::string bytes;
    StringOutput output (bytes);
    for (const Encoding encoding : { Encoding::UNKNOWN, Encoding::UTF32LE, Encoding::UTF32BE })
    {
        ASSERT_EQ (getError ([&] { cookjson::EncodedOutput<StringOutput> encoded (output, encoding); }), STATE);
        ASSERT_EQ (getError ([&] { cookjson::Utf16EncodedOutput<StringOutput> encoded (output, encoding); }), STATE);

        std::uint32_t code;
        const unsigned char in[4] = { '1', 0, 0, 0 };
        unsigned char out[4];
        ASSERT_EQ (getError ([&] { cookjson::Transcoder::decode (encoding, false, in, in + 4, code); }), STATE);
        ASSERT_EQ (getError ([&] { cookjson::Transcoder::encode (encoding, '1', out); }), STATE);
    }
    ASSERT_TRUE (bytes.empty ());
}

static void
testReader ()
{
    const std::string utf8 = "{\"caf\xc3\xa9\": [\"\xe4\xb8\xad\", 1.5, -2]}";
    const JsonValue expected = cookjson::parseJson (utf8);
    const std::u32string json = U"{\"caf\u00e9\": [\"\u4e2d\", 1.5, -2]}";
    for (const Encoding encoding : ENCODINGS)
    {
        const std::string bytes = encode (json, encoding, true);
        ChunkSource chunks (bytes, 3);
        AutoSource<ChunkSource> source (chunks);
        JsonReader<AutoSource<ChunkSource> > reader (source);
        ASSERT_TRUE (cookjson::readValue (reader) == expected);
        reader.finish ();

        // with a source from the library
        std::istringstream stream (bytes);
        cookjson::StreamSource<> streamSource (stream, 5);
        Utf16AutoSource<cookjson::StreamSource<> > source16 (streamSource);
        JsonReader<Utf16AutoSource<cookjson::StreamSource<> > > reader16 (source16);
        ASSERT_TRUE (cookjson::readValue (reader16) == cookjson::parseJson (cookjson::toUtf16 (utf8)));
    }

    // A document that is shorter than the bytes to find the encoding
    cookjson::MemorySource digit ("1");
    AutoSource<cookjson::MemorySource> digitSource (digit);
    JsonReader<AutoSource<cookjson::MemorySource> > digitReader (digitSource);
    ASSERT_EQ (cookjson::readValue (digitReader).getInt<int> (), 1);

    // Errors of the reader are found after the conversion.
    const std::string bad = encode (U"[1,]", Encoding::UTF16BE, false);
    ASSERT_EQ (getError ([&]
    {
        cookjson::MemorySource memory (bad);
        AutoSource<cookjson::MemorySource> source (memory);
        JsonReader<AutoSource<cookjson::MemorySource> > reader (source);
        cookjson::readValue (reader);
    }), SYNTAX);
}

// UTF-8 as the characters of a writer.
template<class Char>
static std::basic_string<Char> toChars (const std::string& utf8);

template<>
std::string
toChars<char> (const std::string& utf8)
{
    return utf8;
}

template<>
std::u16string
toChars<char16_t> (const std::string& utf8)
{
    return cookjson::toUtf16 (utf8);
}

// Write a document with a writer of Char, to an encoding.
template<class Char>
static std::string
writeAs (Encoding encoding, bool bom)
{
    std::string bytes;
    StringOutput output (bytes);
    cookjson::BasicEncodedOutput<Char, StringOutput> encoded (output, encoding);
    ASSERT_TRUE (encoded.getEncoding () == encoding);
    JsonWriter<cookjson::BasicEncodedOutput<Char, StringOutput> > writer (encoded, 0, bom);
    writer.startObject ();
    writer.write (toChars<Char> ("caf\xc3\xa9"), toChars<Char> ("\xe4\xb8\xad \xf0\x9f\x98\x80"));
    writer.write (toChars<Char> ("long"), toChars<Char> (std::string (3000, 'x') + "\xc3\xa9"));
    writer.endObject ();
    writer.finish ();
    return bytes;
}

static void
testWrite ()
{
    const std::u32string json = U"{\"caf\u00e9\":\"\u4e2d \U0001f600\",\"long\":\"" + std::u32string (3000, 'x') + U"\u00e9\"}";
    for (const Encoding encoding : ENCODINGS)
    {
        for (const bool bom : { false, true })
        {
            const std::string expected = encode (json, encoding, bom);
            ASSERT_TRUE (writeAs<char> (encoding, bom) == expected);
            ASSERT_TRUE (writeAs<char16_t> (encoding, bom) == expected);
        }
    }

    // A character can be split between two calls.
    std::string bytes;
    StringOutput output (bytes);
    cookjson::EncodedOutput<StringOutput> encoded (output, Encoding::UTF16BE);
    const std::string text = "\xf0\x9f\x98\x80\xc3\xa9";
    for (const char ch : text)
    {
        encoded.write (&ch, 1);
    }
    ASSERT_TRUE (bytes == encode (U"\U0001f600\u00e9", Encoding::UTF16BE, false));

    std::string bytes16;
    StringOutput output16 (bytes16);
    cookjson::Utf16EncodedOutput<StringOutput> encoded16 (output16, Encoding::UTF8);
    const std::u16string text16 = u"\U0001f600";
    encoded16.write (text16.data (), 1);
    encoded16.write (text16.data () + 1, 1);
    ASSERT_TRUE (bytes16 == encode (U"\U0001f600", Encoding::UTF8, false));

    // Text that is converted has to be valid.
    std::string ignored;
    StringOutput ignoredOutput (ignored);
    cookjson::EncodedOutput<StringOutput> utf16 (ignoredOutput, Encoding::UTF16LE);
    ASSERT_EQ (getError ([&] { utf16.write ("\xff", 1); }), SYNTAX);
    cookjson::Utf16EncodedOutput<StringOutput> utf8 (ignoredOutput, Encoding::UTF8);
    const char16_t lone[] = { 0xdc00 };
    ASSERT_EQ (getError ([&] { utf8.write (lone, 1); }), SYNTAX);
    // Writing again after an error in a split character throws it again.
    cookjson::EncodedOutput<StringOutput> split (ignoredOutput, Encoding::UTF16LE);
    split.write ("[\xe2", 2);
    for (int i = 0; i < 8; ++i)
    {
        ASSERT_EQ (getError ([&] { split.write ("A", 1); }), SYNTAX);
    }
    // A long text in one write () fills the buffer more than once.
    std::string longBytes;
    StringOutput longOutput (longBytes);
    cookjson::EncodedOutput<StringOutput> longUtf16 (longOutput, Encoding::UTF16BE);
    const std::string longText (5000, 'x');
    longUtf16.write (longText.data (), longText.size ());
    ASSERT_TRUE (longBytes == encode (std::u32string (5000, 'x'), Encoding::UTF16BE, false));
    // UTF-16 to UTF-16 only changes the byte order.
    cookjson::Utf16EncodedOutput<StringOutput> swapped (ignoredOutput, Encoding::UTF16BE);
    swapped.write (lone, 1);
}

// Gives chunks, and then fails, as a connection that is lost.
struct LostSource
{
    explicit LostSource (std::initializer_list<std::string> list) : chunks (list), count (0) {}

    bool
    read (const char*& begin, const char*& end)
    {
        if (count == chunks.size ())
        {
            throw JsonException (JsonError::IO, "lost");
        }
        begin = chunks[count].data ();
        end = begin + chunks[count].size ();
        ++count;
        return true;
    }

    std::vector<std::string>    chunks;
    std::size_t                 count;
};

// Read a value, and get the error of what follows.
template<class Char>
static int
readBeforeError (LostSource& source, const std::string& expected)
{
    typedef cookjson::BasicAutoSource<Char, LostSource> Source;
    Source converted (source);
    JsonReader<Source> reader (converted);
    std::basic_string<Char> text;
    text = cookjson::toJson (cookjson::readValue (reader));
    ASSERT_TRUE (text == toChars<Char> (expected));
    ASSERT_EQ (source.count, source.chunks.size ());
    return getError ([&] { reader.finish (); });
}

// A source is not read before its text is needed, and an error comes after the
// text before it.
static void
testReadAhead ()
{
    const int io = static_cast<int> (JsonError::IO);
    for (const Encoding encoding : ENCODINGS)
    {
        const std::string first = encode (U"[\"\u4e2d", encoding, false);
        const std::string second = encode (U"\", 12]", encoding, false);
        const std::string expected = "[\"\xe4\xb8\xad\",12]";
        LostSource source8 = LostSource ({ first, second });
        ASSERT_EQ (readBeforeError<char> (source8, expected), io);
        LostSource source16 = LostSource ({ first, second });
        ASSERT_EQ (readBeforeError<char16_t> (source16, expected), io);

        // A chunk that ends inside of a character
        LostSource split = LostSource ({ (first + second).substr (0, first.size () - 1),
                                         (first + second).substr (first.size () - 1) });
        ASSERT_EQ (readBeforeError<char16_t> (split, expected), io);
    }

    // Fewer than 4 bytes can be enough to find the encoding.
    LostSource small = LostSource ({ "[", "]" });
    ASSERT_EQ (readBeforeError<char> (small, "[]"), io);
    LostSource small16 = LostSource ({ "[]" });
    ASSERT_EQ (readBeforeError<char16_t> (small16, "[]"), io);

    for (const std::string& start : { std::string ("\0[", 2), std::string ("[\0]", 3) })
    {
        LostSource lost = LostSource ({ start });
        AutoSource<LostSource> converted (lost);
        JsonReader<AutoSource<LostSource> > startReader (converted);
        ASSERT_TRUE (startReader.next () == cookjson::Event::START_ARRAY);
    }
    // All combinations of the bytes that matter give the encoding of 4 bytes.
    const std::string values ("\0[\xef\xbb\xbf\xfe\xff", 7);
    for (std::size_t i = 0; i < 7 * 7 * 7 * 7; ++i)
    {
        const std::string head = { values[i % 7], values[i / 7 % 7], values[i / 49 % 7], values[i / 343] };
        std::size_t bomSize;
        const Encoding expected =
            cookjson::Transcoder::detect (reinterpret_cast<const unsigned char*> (head.data ()), 4, bomSize);
        ChunkSource bytes (head, 1);
        AutoSource<ChunkSource> converted (bytes);
        getError ([&] { readAll (converted); });
        ASSERT_TRUE (converted.getEncoding () == expected);
    }

    // A source that fails before the encoding is known can be read again.
    LostSource retried = LostSource ({ "[" });
    AutoSource<LostSource> retriedSource (retried);
    const char* begin;
    const char* end;
    ASSERT_EQ (getError ([&] { retriedSource.read (begin, end); }), io);
    ASSERT_EQ (getError ([&] { retriedSource.read (begin, end); }), io);
    retried.chunks.push_back ("]");
    ASSERT_TRUE (retriedSource.read (begin, end));
    ASSERT_EQ (std::string (begin, end), "[]");

    // Text after the value that is not valid, or not complete
    LostSource invalid = LostSource ({ "[1, 2] \xff" });
    Utf16AutoSource<LostSource> invalidSource (invalid);
    JsonReader<Utf16AutoSource<LostSource> > invalidReader (invalidSource);
    ASSERT_TRUE (cookjson::toJson (cookjson::readValue (invalidReader)) == u"[1,2]");
    try
    {
        invalidReader.finish ();
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        // This is from the conversion, and not from the reader.
        ASSERT_EQ (std::string (ex.what ()), "the input is not valid UTF-8");
    }
    const std::string cut = "[1, 2] \xe4\xb8";
    ChunkSource chunks (cut, 100);
    Utf16AutoSource<ChunkSource> source (chunks);
    JsonReader<Utf16AutoSource<ChunkSource> > reader (source);
    ASSERT_TRUE (cookjson::toJson (cookjson::readValue (reader)) == u"[1,2]");
    ASSERT_EQ (getError ([&] { reader.finish (); }), EOF_ERROR);
}

int
main ()
{
    testRead ();
    testInvalid ();
    testUnsupported ();
    testReader ();
    testReadAhead ();
    testWrite ();
    std::cout << "All tests passed." << std::endl;
    return 0;
}
