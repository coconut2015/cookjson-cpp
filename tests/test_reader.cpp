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
#include <clocale>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <memory>
#include <new>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>

#include <cookjson.h>

#include "test_allocator.h"
#include "unittest.h"

using cookjson::Event;
using cookjson::JsonError;
using cookjson::JsonException;
using cookjson::JsonReader;
using cookjson::MemorySource;
using cookjson::Utf16MemorySource;

// Gives out small chunks, each in new memory that is freed by the next
// read ().  Address sanitizer then finds any use of an old chunk.
template<class Char>
class BasicChunkSource
{
public:
    BasicChunkSource (const std::basic_string<Char>& input, std::size_t chunkSize)
    : m_input (input),
      m_chunkSize (chunkSize),
      m_pos (0)
    {
    }

    bool
    read (const Char*& begin, const Char*& end)
    {
        m_chunk.reset ();
        const std::size_t size = (std::min) (m_chunkSize, m_input.size () - m_pos);
        if (size == 0)
        {
            return false;
        }
        m_chunk.reset (new Char[size]);
        std::copy_n (m_input.data () + m_pos, size, m_chunk.get ());
        m_pos += size;
        begin = m_chunk.get ();
        end = begin + size;
        return true;
    }

private:
    const std::basic_string<Char>&  m_input;
    std::size_t                     m_chunkSize;
    std::size_t                     m_pos;
    std::unique_ptr<Char[]>         m_chunk;
};

// A UTF-8 source does not need a char_type.
typedef BasicChunkSource<char> ChunkSource;

class Utf16ChunkSource : public BasicChunkSource<char16_t>
{
public:
    typedef char16_t char_type;

    Utf16ChunkSource (const std::u16string& input, std::size_t chunkSize)
    : BasicChunkSource<char16_t> (input, chunkSize)
    {
    }
};

// Convert to UTF-16.  Returns false if the input is not valid UTF-8.
static bool
toUtf16 (const std::string& str, std::u16string& result)
{
    result.clear ();
    for (std::size_t i = 0; i < str.size ();)
    {
        const unsigned char first = static_cast<unsigned char> (str[i++]);
        const int extra = first < 0x80 ? 0 : first < 0xc0 ? -1 : first < 0xe0 ? 1 : first < 0xf0 ? 2 : first < 0xf8 ? 3 : -1;
        if (extra < 0 || str.size () - i < static_cast<std::size_t> (extra))
        {
            return false;
        }
        std::uint32_t code = extra == 0 ? first : first & (0x3fu >> extra);
        for (int j = 0; j < extra; ++j)
        {
            const unsigned char next = static_cast<unsigned char> (str[i++]);
            if ((next & 0xc0) != 0x80)
            {
                return false;
            }
            code = (code << 6) | (next & 0x3fu);
        }
        if (code >= 0x10000)
        {
            code -= 0x10000;
            result.push_back (static_cast<char16_t> (0xd800 + (code >> 10)));
            code = 0xdc00 + (code & 0x3ff);
        }
        result.push_back (static_cast<char16_t> (code));
    }
    return true;
}

static std::u16string
toUtf16 (const std::string& str)
{
    std::u16string result;
    ASSERT_TRUE (toUtf16 (str, result));
    return result;
}

// Convert to UTF-8, so that the results of the readers can be compared.
static std::string
toUtf8 (const std::string& str)
{
    return str;
}

static std::string
toUtf8 (const std::u16string& str)
{
    std::string result;
    for (std::size_t i = 0; i < str.size (); ++i)
    {
        std::uint32_t code = str[i];
        if (code >= 0xd800 && code < 0xdc00)
        {
            ASSERT_TRUE (i + 1 < str.size () && str[i + 1] >= 0xdc00 && str[i + 1] < 0xe000);
            code = 0x10000 + ((code - 0xd800) << 10) + (str[++i] - 0xdc00u);
        }
        const int extra = code < 0x80 ? 0 : code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
        static const unsigned int prefixes[] = { 0, 0xc0, 0xe0, 0xf0 };
        result.push_back (static_cast<char> (prefixes[extra] | (code >> (6 * extra))));
        for (int j = extra - 1; j >= 0; --j)
        {
            result.push_back (static_cast<char> (0x80 | ((code >> (6 * j)) & 0x3f)));
        }
    }
    return result;
}

// The options of describe ().  true is COMMENTS.
enum Options : unsigned
{
    COMMENTS = 1,
    TRAILING_COMMAS = 2,
    NAN_INFINITY = 4,
    APOSTROPHE = 8
};

// Describe every event, or the error that ended the parsing.  The positions
// are optional, since they depend on the encoding.
template<class Source>
static std::string
describe (Source& source, unsigned options, bool positions = true)
{
    std::ostringstream out;
    JsonReader<Source> reader (source);
    reader.setAllowComments ((options & COMMENTS) != 0);
    reader.setAllowTrailingCommas ((options & TRAILING_COMMAS) != 0);
    reader.setAllowNanAndInfinity ((options & NAN_INFINITY) != 0);
    reader.setAllowEscapedApostrophe ((options & APOSTROPHE) != 0);
    try
    {
        while (reader.hasNext ())
        {
            const Event event = reader.next ();
            out << getEventName (event);
            if (positions)
            {
                out << '@' << reader.getLocation ().line
                    << ':' << reader.getLocation ().column << ':' << reader.getLocation ().offset;
            }
            if (event == Event::KEY_NAME || event == Event::VALUE_STRING || event == Event::VALUE_NUMBER)
            {
                std::basic_string<typename JsonReader<Source>::char_type> str;
                reader.getString (str);
                out << '=' << toUtf8 (str);
            }
            out << '\n';
        }
        reader.finish ();
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (!reader.hasNext ());
        out << "error ";
        if (positions)
        {
            out << ex.what ();
        }
        else
        {
            out << static_cast<int> (ex.getError ()) << " line " << ex.getLocation ().line;
        }
        out << '\n';
    }
    return out.str ();
}

// The bytes of UTF-16 in a file.
static std::string
toBytes (const std::u16string& str, bool bigEndian)
{
    std::string bytes;
    for (const char16_t unit : str)
    {
        const char low = static_cast<char> (unit & 0xff);
        const char high = static_cast<char> (unit >> 8);
        bytes.push_back (bigEndian ? high : low);
        bytes.push_back (bigEndian ? low : high);
    }
    return bytes;
}

// Check that the UTF-16 reader has the same result as the UTF-8 reader.
static void
checkUtf16 (const std::string& json, unsigned options)
{
    std::u16string json16;
    if (!toUtf16 (json, json16))
    {
        return;
    }
    // The positions are the same if there is one byte for each code unit.
    const bool positions = json16.size () == json.size ();
    MemorySource source (json.data (), json.size ());
    const std::string expected = describe (source, options, positions);

    const auto check = [&] (std::string result)
    {
        // Only the description of unprintable characters is different.
        const std::string unit = "unexpected code unit 0x00";
        const std::size_t pos = result.find (unit);
        if (pos != std::string::npos)
        {
            result.replace (pos, unit.size (), "unexpected byte 0x");
        }
        ASSERT_EQ (result, expected);
    };
    Utf16MemorySource source16 (json16.data (), json16.size ());
    check (describe (source16, options, positions));
    for (std::size_t size = 1; size <= 9; ++size)
    {
        Utf16ChunkSource chunks (json16, size);
        check (describe (chunks, options, positions));
    }

    // The byte order is only known if the first character is a valid one.
    if (json16.empty () || json16[0] < 0x80 || json16[0] == 0xfeff)
    {
        for (const bool bigEndian : { false, true })
        {
            for (const std::size_t size : std::initializer_list<std::size_t> { 1, 3, 4, 100 })
            {
                std::istringstream stream (toBytes (json16, bigEndian));
                cookjson::Utf16StreamSource<> streamSource (stream, size);
                check (describe (streamSource, options, positions));
            }
        }
    }
}

// Parse the input whole, in small chunks, and as UTF-16.  The results must be
// the same.
static std::string
parse (const std::string& json, unsigned options = 0)
{
    MemorySource source (json.data (), json.size ());
    const std::string expected = describe (source, options);
    for (std::size_t size = 1; size <= 9; ++size)
    {
        ChunkSource chunks (json, size);
        ASSERT_EQ (describe (chunks, options), expected);
    }
    checkUtf16 (json, options);
    return expected;
}

static bool
isValid (const std::string& json, unsigned options = 0)
{
    return parse (json, options).find ("error ") == std::string::npos;
}

// Parse a JSON value that is a string.
static std::string
parseString (const std::string& json)
{
    const std::string result = parse (json);
    const std::string prefix = "VALUE_STRING@1:1:0=";
    ASSERT_EQ (result.compare (0, prefix.size (), prefix), 0);
    return result.substr (prefix.size (), result.size () - prefix.size () - 1);
}

typedef JsonReader<MemorySource>        Reader;
typedef JsonReader<Utf16MemorySource>   Utf16Reader;

// Run a function on a reader that is at a number.
template<class Source, class Char, class Function>
static void
withNumber (const std::basic_string<Char>& json, Function function)
{
    Source source (json.data (), json.size ());
    JsonReader<Source> reader (source);
    ASSERT_TRUE (reader.next () == Event::VALUE_NUMBER);
    function (reader);
}

// Returns false if the number is out of range.
template<class Int, class Source, class Char>
static bool
readInt (const std::basic_string<Char>& json, Int& value)
{
    try
    {
        withNumber<Source> (json, [&] (JsonReader<Source>& reader)
        {
            value = reader.template getInt<Int> ();
        });
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (ex.getError () == JsonError::RANGE);
        return false;
    }
    return true;
}

template<class Int>
static Int
toInt (const char* json)
{
    Int value = 0;
    Int value16 = 0;
    ASSERT_TRUE ((readInt<Int, MemorySource> (std::string (json), value)));
    ASSERT_TRUE ((readInt<Int, Utf16MemorySource> (toUtf16 (json), value16)));
    ASSERT_EQ (value, value16);
    return value;
}

template<class Int>
static bool
isOutOfRange (const char* json)
{
    Int value;
    return !readInt<Int, MemorySource> (std::string (json), value) &&
           !readInt<Int, Utf16MemorySource> (toUtf16 (json), value);
}

static double
toDouble (const char* json)
{
    double value = 0;
    double value16 = 0;
    withNumber<MemorySource> (std::string (json), [&] (Reader& reader) { value = reader.getDouble (); });
    withNumber<Utf16MemorySource> (toUtf16 (json), [&] (Utf16Reader& reader) { value16 = reader.getDouble (); });
    ASSERT_EQ (value, value16);
    ASSERT_EQ (std::signbit (value), std::signbit (value16));
    return value;
}

static void
testEvents ()
{
    ASSERT_EQ (parse ("{\"a\": [1, true, false, null],\n \"b\": {}}"),
               "START_OBJECT@1:1:0\n"
               "KEY_NAME@1:2:1=a\n"
               "START_ARRAY@1:7:6\n"
               "VALUE_NUMBER@1:8:7=1\n"
               "VALUE_TRUE@1:11:10\n"
               "VALUE_FALSE@1:17:16\n"
               "VALUE_NULL@1:24:23\n"
               "END_ARRAY@1:28:27\n"
               "KEY_NAME@2:2:31=b\n"
               "START_OBJECT@2:7:36\n"
               "END_OBJECT@2:8:37\n"
               "END_OBJECT@2:9:38\n");
    // Any value can be the root.
    ASSERT_EQ (parse ("12"), "VALUE_NUMBER@1:1:0=12\n");
    ASSERT_EQ (parse (" null "), "VALUE_NULL@1:2:1\n");
    // A byte order mark is skipped.
    ASSERT_EQ (parse ("\xef\xbb\xbf[]"), "START_ARRAY@1:1:3\nEND_ARRAY@1:2:4\n");
}

static void
testStrings ()
{
    ASSERT_EQ (parseString ("\"\""), "");
    ASSERT_EQ (parseString ("\"abc\""), "abc");
    ASSERT_EQ (parseString ("\"\\\"\\\\\\/\\b\\f\\n\\r\\tx\""), "\"\\/\b\f\n\r\tx");
    ASSERT_EQ (parseString ("\"a\\u0041\\u00e9\\u4E2d!\""), "aA\xc3\xa9\xe4\xb8\xad!");
    ASSERT_EQ (parseString ("\"\\ud83d\\ude00\""), "\xf0\x9f\x98\x80");
    ASSERT_EQ (parseString ("\"\xf0\x9f\x98\x80\""), "\xf0\x9f\x98\x80");
    // next to the surrogates
    ASSERT_EQ (parseString ("\"\\ud7ff\\ue000                \""), "\xed\x9f\xbf\xee\x80\x80                ");
    ASSERT_EQ (parseString ("\"\\ud800\\udc00\\udbff\\udfff                \""),
               "\xf0\x90\x80\x80\xf4\x8f\xbf\xbf                ");
    ASSERT_EQ (parseString ("\"a\\u0000b\""), std::string ("a\0b", 3));

    const char* invalid[] =
    {
        "\"", "\"a", "\"\\", "\"\\x\"", "\"\\u12\"", "\"\\u12g4\"", "\"\n\"",
        "\"\\ud83d\"", "\"\\ud83dx\"", "\"\\ud83d\\n\"", "\"\\ud83d\\u0041\"", "\"\\ude00\"",
        "\"\\ud83d\\ue000\"", "\"\\ud83d\\ue000                \"", "\"\\ud83d\\ud83d                \"",
        "\"\\ud83d\\n                \"", "\"\\ude00                \"", "\"\\x                \""
    };
    for (const char* json : invalid)
    {
        ASSERT_TRUE (!isValid (json));
    }
}

// Parse a string with the validation of its encoding, in chunks of each size.
template<class Char>
static bool
isValidEncoding (const std::basic_string<Char>& text)
{
    typedef cookjson::BasicMemorySource<Char> Memory;
    typedef typename std::conditional<sizeof (Char) == 1, ChunkSource, Utf16ChunkSource>::type Chunks;
    const std::basic_string<Char> quote (1, '"');
    const std::basic_string<Char> json = std::basic_string<Char> (2, ' ') + quote + text + quote;

    Memory source (json);
    JsonReader<Memory> reader (source);
    ASSERT_TRUE (!reader.isValidateEncoding ());
    // It is not checked by default.
    ASSERT_TRUE (reader.next () == Event::VALUE_STRING);

    bool valid = true;
    for (std::size_t size = 1; size <= json.size (); ++size)
    {
        Chunks chunks (json, size);
        JsonReader<Chunks> checked (chunks);
        checked.setValidateEncoding (true);
        ASSERT_TRUE (checked.isValidateEncoding ());
        bool result = true;
        try
        {
            checked.next ();
            checked.finish ();
        }
        catch (const JsonException& ex)
        {
            result = false;
            ASSERT_TRUE (ex.getError () == JsonError::SYNTAX);
            ASSERT_EQ (ex.getLocation ().offset, 2u);       // where the string starts
            ASSERT_EQ (ex.getLocation ().column, 3u);
            ASSERT_TRUE (!checked.hasNext ());
        }
        ASSERT_TRUE (size == 1 || result == valid);
        valid = result;
    }
    return valid;
}

// Whether UTF-8 is valid, by decoding it and encoding it again.
static bool
isValidUtf8 (const std::string& text)
{
    for (std::size_t i = 0; i < text.size ();)
    {
        const unsigned int first = static_cast<unsigned char> (text[i]);
        const std::size_t size = first < 0x80 ? 1 : first < 0xc0 ? 0 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : first < 0xf8 ? 4 : 0;
        if (size == 0 || size > text.size () - i)
        {
            return false;
        }
        unsigned long code = size == 1 ? first : first & (0x7fu >> size);
        for (std::size_t j = 1; j < size; ++j)
        {
            const unsigned int next = static_cast<unsigned char> (text[i + j]);
            if ((next & 0xc0) != 0x80)
            {
                return false;
            }
            code = code << 6 | (next & 0x3f);
        }
        const std::size_t shortest = code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
        if (size != shortest || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff))
        {
            return false;
        }
        i += size;
    }
    return true;
}

static void
testEncoding ()
{
    for (const char* text : { "", "a", "twelve chars", "\xc2\x80", "\xdf\xbf", "\xe0\xa0\x80", "\xed\x9f\xbf", "\xee\x80\x80",
                              "\xef\xbf\xbf", "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf", "long enough \xe4\xb8\xad\xe6\x96\x87 text",
                              "\xc3\xa9\\u00e9\\n\xc3\xa9", "\\ud83d\\ude00" })
    {
        ASSERT_TRUE (isValidEncoding (std::string (text)));
    }
    for (const char* text : { "\x80", "\xbf", "\xc0\x80", "\xc1\xbf", "\xc2", "\xc2\x41", "\xc2\xc0", "\xe0\x9f\xbf", "\xe4\xb8",
                              "\xe4\xb8\x41", "\xe4\x41\xad", "\xed\xa0\x80", "\xed\xbf\xbf", "\xf0\x8f\xbf\xbf",
                              "\xf0\x90\x80", "\xf0\x90\x80\x41", "\xf0\x90\x41\x80", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80",
                              "\xff", "long enough text \xe4\xb8", "\x80 long enough text",
                              "\xc3\\u0041", "\xc3\\u00e9", "\\u00e9\xa9", "\xe4\\n\xb8\xad" })
    {
        ASSERT_TRUE (!isValidEncoding (std::string (text)));
    }

    // All sequences of two bytes, and those of four with the bytes at the limits
    for (unsigned int i = 0; i < 0x10000; ++i)
    {
        const std::string text { static_cast<char> (i >> 8), static_cast<char> (i & 0xff) };
        ASSERT_EQ (cookjson::isValidText (text.data (), text.data () + 2), isValidUtf8 (text));
    }
    const unsigned char limits[] = { 0x41, 0x7f, 0x80, 0x8f, 0x90, 0x9f, 0xa0, 0xbf, 0xc0, 0xc1, 0xc2, 0xdf, 0xe0, 0xe1,
                                     0xec, 0xed, 0xee, 0xef, 0xf0, 0xf1, 0xf3, 0xf4, 0xf5, 0xff };
    for (unsigned char a : limits)
    {
        for (unsigned char b : limits)
        {
            for (unsigned char c : limits)
            {
                for (unsigned char d : limits)
                {
                    const std::string text { static_cast<char> (a), static_cast<char> (b), static_cast<char> (c),
                                             static_cast<char> (d) };
                    ASSERT_EQ (cookjson::isValidText (text.data (), text.data () + 4), isValidUtf8 (text));
                }
            }
        }
    }

    const char16_t high = 0xd83d;
    const char16_t low = 0xde00;
    ASSERT_TRUE (isValidEncoding (std::u16string (u"a\ud7ff\ue000\uffff")));
    ASSERT_TRUE (isValidEncoding (std::u16string { 'a', high, low, high, low }));
    ASSERT_TRUE (isValidEncoding (std::u16string { 0xd800, 0xdc00, 0xdbff, 0xdfff }));
    ASSERT_TRUE (!isValidEncoding (std::u16string { high }));
    ASSERT_TRUE (!isValidEncoding (std::u16string { low }));
    ASSERT_TRUE (!isValidEncoding (std::u16string { high, 'a' }));
    ASSERT_TRUE (!isValidEncoding (std::u16string { high, 0xe000 }));
    ASSERT_TRUE (!isValidEncoding (std::u16string { high, high, low }));
    ASSERT_TRUE (!isValidEncoding (std::u16string { low, high }));

    // Keys are checked, and values that are skipped.
    for (const char* json : { "{\"\xff\": 1}", "{\"a\": [\"\xff\"]}" })
    {
        MemorySource source (json);
        JsonReader<MemorySource> reader (source);
        reader.setValidateEncoding (true);
        reader.next ();
        bool thrown = false;
        try
        {
            reader.skipObject ();
        }
        catch (const JsonException& ex)
        {
            thrown = ex.getError () == JsonError::SYNTAX;
        }
        ASSERT_TRUE (thrown);
    }
}

static void
testErrors ()
{
    const char* invalid[] =
    {
        "", " ", "[", "{", "]", "}", "[1", "[1,", "[1,]", "[,1]", "[1 2]", "[1}",
        "{\"a\"", "{\"a\":", "{\"a\":1", "{\"a\":1,}", "{\"a\":]", "{\"a\" 1}",
        "{\"a\",1}", "{1:2}", "{\"a\":1]", "{]", "[}", "tru", "trux", "nul", "[truefalse]",
        "-", "-a", "01", "[01]", "1.", "1.x", ".5", "+1", "1e", "1e+", "1ex",
        "[] []", "1 2", "// c\n1", "\xef\xbb[]",
        // literals that are wrong with more text after them
        "[trux]", "[nulx]", "[falsx]", "[falsE]", "[nul1, 2]", "[tRue]"
    };
    for (const char* json : invalid)
    {
        ASSERT_TRUE (!isValid (json));
    }
    ASSERT_TRUE (!isValid (std::string ("[\0]", 3)));

    ASSERT_EQ (parse ("[1,\n x]"),
               "START_ARRAY@1:1:0\n"
               "VALUE_NUMBER@1:2:1=1\n"
               "error line 2, column 2, offset 5: unexpected character 'x'\n");
    ASSERT_EQ (parse ("[falsE]"),
               "START_ARRAY@1:1:0\n"
               "error line 1, column 6, offset 5: unexpected character 'E'\n");
    ASSERT_EQ (parse ("[1"),
               "START_ARRAY@1:1:0\n"
               "VALUE_NUMBER@1:2:1=1\n"
               "error line 1, column 3, offset 2: unexpected end of input\n");

    // The position is the character that should be the second half of a
    // surrogate pair, or the end of an escape sequence that is the wrong half.
    const std::string unpaired = ": unpaired surrogate in a \\u escape sequence\n";
    ASSERT_EQ (parse ("\"\\ud800x\""), "error line 1, column 8, offset 7" + unpaired);
    ASSERT_EQ (parse ("\"\\ud800\""), "error line 1, column 8, offset 7" + unpaired);
    ASSERT_EQ (parse ("\"\\ud800\n\""), "error line 1, column 8, offset 7" + unpaired);
    ASSERT_EQ (parse ("\"\\ud800\\q\""), "error line 1, column 9, offset 8" + unpaired);
    ASSERT_EQ (parse ("[\n\"\\ud800\\n\"]"),
               "START_ARRAY@1:1:0\n"
               "error line 2, column 9, offset 10" + unpaired);
    ASSERT_EQ (parse ("\"\\ud800\\u0041\""), "error line 1, column 13, offset 12" + unpaired);
    ASSERT_EQ (parse ("\"\\udc00\""), "error line 1, column 7, offset 6" + unpaired);
    ASSERT_EQ (parse ("\"\\ud800"), "error line 1, column 8, offset 7: unexpected end of input\n");
    ASSERT_EQ (parse ("\"\\ud800\\"), "error line 1, column 9, offset 8: unexpected end of input\n");
}

static void
testComments ()
{
    ASSERT_EQ (parse ("/* a\n **/[// b\n1/**/]// c", true),
               "START_ARRAY@2:5:9\n"
               "VALUE_NUMBER@3:1:15=1\n"
               "END_ARRAY@3:6:20\n");
    ASSERT_TRUE (!isValid ("[/]", true));
    ASSERT_TRUE (!isValid ("[/* ]", true));
    ASSERT_TRUE (!isValid ("[/*/]", true));
    ASSERT_TRUE (!isValid ("[// ]", true));
}

static void
testTrailingCommas ()
{
    ASSERT_EQ (parse ("[1,]", TRAILING_COMMAS),
               "START_ARRAY@1:1:0\n"
               "VALUE_NUMBER@1:2:1=1\n"
               "END_ARRAY@1:4:3\n");
    ASSERT_EQ (parse ("{\"a\":1 , }", TRAILING_COMMAS),
               "START_OBJECT@1:1:0\n"
               "KEY_NAME@1:2:1=a\n"
               "VALUE_NUMBER@1:6:5=1\n"
               "END_OBJECT@1:10:9\n");
    ASSERT_TRUE (isValid ("[[1,],{\"a\":[],},]", TRAILING_COMMAS));
    ASSERT_TRUE (isValid ("[1,/* c */]", TRAILING_COMMAS | COMMENTS));
    ASSERT_TRUE (!isValid ("[1,]"));
    ASSERT_TRUE (!isValid ("{\"a\":1,}"));
    ASSERT_TRUE (!isValid ("[,]", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("{,}", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("[1,,]", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("{\"a\":1,,}", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("[1,}", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("{\"a\":1,]", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("{\"a\",}", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("{\"a\":,}", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("[1,", TRAILING_COMMAS));
    ASSERT_TRUE (!isValid ("1,", TRAILING_COMMAS));

    MemorySource source ("[1,]");
    Reader reader (source);
    ASSERT_TRUE (!reader.isAllowTrailingCommas ());
    reader.setAllowTrailingCommas (true);
    ASSERT_TRUE (reader.isAllowTrailingCommas ());
    ASSERT_TRUE (cookjson::readValue (reader) == cookjson::parseJson ("[1]"));
    reader.finish ();
}

// Read a document that is NaN or Infinity with the option.
template<class Source>
static void
readSpecialNumber (Source& source, const std::string& json, double expected)
{
    JsonReader<Source> reader (source);
    reader.setAllowNanAndInfinity (true);
    ASSERT_TRUE (reader.next () == Event::VALUE_NUMBER);
    ASSERT_TRUE (!reader.isIntegralNumber ());
    std::basic_string<typename JsonReader<Source>::char_type> text;
    reader.getString (text);
    ASSERT_EQ (toUtf8 (text), json);
    const double value = reader.getDouble ();
    if (std::isnan (expected))
    {
        ASSERT_TRUE (std::isnan (value));
    }
    else
    {
        ASSERT_EQ (value, expected);
    }
    bool thrown = false;
    try
    {
        reader.getInt ();
    }
    catch (const JsonException& ex)
    {
        thrown = ex.getError () == JsonError::RANGE;
    }
    ASSERT_TRUE (thrown);
    reader.finish ();
}

// Read NaN or Infinity in every encoding and chunk size.
static void
checkSpecialNumber (const std::string& json, double expected)
{
    MemorySource source (json.data (), json.size ());
    readSpecialNumber (source, json, expected);
    const std::u16string json16 = toUtf16 (json);
    Utf16MemorySource source16 (json16.data (), json16.size ());
    readSpecialNumber (source16, json, expected);
    for (std::size_t size = 1; size <= 9; ++size)
    {
        ChunkSource chunks (json, size);
        readSpecialNumber (chunks, json, expected);
        Utf16ChunkSource chunks16 (json16, size);
        readSpecialNumber (chunks16, json, expected);
    }
}

static void
testNanAndInfinity ()
{
    checkSpecialNumber ("NaN", std::numeric_limits<double>::quiet_NaN ());
    checkSpecialNumber ("Infinity", std::numeric_limits<double>::infinity ());
    checkSpecialNumber ("-Infinity", -std::numeric_limits<double>::infinity ());

    ASSERT_EQ (parse ("[NaN,-Infinity,Infinity]", NAN_INFINITY),
               "START_ARRAY@1:1:0\n"
               "VALUE_NUMBER@1:2:1=NaN\n"
               "VALUE_NUMBER@1:6:5=-Infinity\n"
               "VALUE_NUMBER@1:16:15=Infinity\n"
               "END_ARRAY@1:24:23\n");
    ASSERT_TRUE (isValid ("{\"a\":NaN}", NAN_INFINITY));
    ASSERT_TRUE (!isValid ("NaN"));
    ASSERT_TRUE (!isValid ("Infinity"));
    ASSERT_TRUE (!isValid ("-Infinity"));
    for (const char* json : { "nan", "NAN", "Na", "N", "-NaN", "+Infinity", "Inf", "-Inf", "infinity",
                              "Infinit", "Infinityy", "NaN1", "-", "-I", "[NaN", "NaN]", "I" })
    {
        ASSERT_TRUE (!isValid (json, NAN_INFINITY));
    }

    MemorySource source ("[NaN, -Infinity, 1]");
    Reader reader (source);
    ASSERT_TRUE (!reader.isAllowNanAndInfinity ());
    reader.setAllowNanAndInfinity (true);
    ASSERT_TRUE (reader.isAllowNanAndInfinity ());
    const cookjson::JsonValue value = cookjson::readValue (reader);
    ASSERT_TRUE (std::isnan (value[0].getDouble ()));
    ASSERT_EQ (value[1].getDouble (), -std::numeric_limits<double>::infinity ());
    ASSERT_EQ (value[2].getInt (), 1);
}

static void
testEscapedApostrophe ()
{
    ASSERT_EQ (parse ("[\"it\\'s\", \"\\'\\'\"]", APOSTROPHE),
               "START_ARRAY@1:1:0\n"
               "VALUE_STRING@1:2:1=it's\n"
               "VALUE_STRING@1:11:10=''\n"
               "END_ARRAY@1:17:16\n");
    ASSERT_TRUE (isValid ("{\"\\'\":\"\\'\\n\\u0041\\'\"}", APOSTROPHE));
    ASSERT_TRUE (!isValid ("\"\\'\""));
    ASSERT_TRUE (!isValid ("'a'", APOSTROPHE));
    ASSERT_TRUE (!isValid ("\"\\'", APOSTROPHE));

    MemorySource source ("\"\\'\"");
    Reader reader (source);
    ASSERT_TRUE (!reader.isAllowEscapedApostrophe ());
    reader.setAllowEscapedApostrophe (true);
    ASSERT_TRUE (reader.isAllowEscapedApostrophe ());
    ASSERT_TRUE (reader.next () == Event::VALUE_STRING);
    ASSERT_TRUE (reader.getString () == cookjson::StringRef ("'"));
}

static void
testIntegers ()
{
    ASSERT_EQ (toInt<std::int64_t> ("0"), 0);
    ASSERT_EQ (toInt<std::int64_t> ("-0"), 0);
    ASSERT_EQ (toInt<std::int8_t> ("127"), 127);
    ASSERT_EQ (toInt<std::int8_t> ("-128"), -128);
    ASSERT_TRUE (isOutOfRange<std::int8_t> ("128"));
    ASSERT_TRUE (isOutOfRange<std::int8_t> ("-129"));
    ASSERT_EQ (toInt<std::int32_t> ("-2147483648"), (std::numeric_limits<std::int32_t>::min) ());
    ASSERT_TRUE (isOutOfRange<std::int32_t> ("2147483648"));
    ASSERT_EQ (toInt<std::int64_t> ("9223372036854775807"), (std::numeric_limits<std::int64_t>::max) ());
    ASSERT_EQ (toInt<std::int64_t> ("-9223372036854775808"), (std::numeric_limits<std::int64_t>::min) ());
    ASSERT_TRUE (isOutOfRange<std::int64_t> ("9223372036854775808"));
    ASSERT_TRUE (isOutOfRange<std::int64_t> ("-9223372036854775809"));
    ASSERT_EQ (toInt<std::uint64_t> ("18446744073709551615"), (std::numeric_limits<std::uint64_t>::max) ());
    ASSERT_TRUE (isOutOfRange<std::uint64_t> ("18446744073709551616"));
    ASSERT_TRUE (isOutOfRange<std::uint64_t> ("99999999999999999999999"));
    ASSERT_EQ (toInt<std::uint32_t> ("-0"), 0u);
    ASSERT_TRUE (isOutOfRange<std::uint32_t> ("-1"));
    ASSERT_TRUE (isOutOfRange<std::int64_t> ("1.0"));
    ASSERT_TRUE (isOutOfRange<std::int64_t> ("1e2"));
}

static void
testDoubles ()
{
    ASSERT_EQ (toDouble ("0"), 0.0);
    ASSERT_TRUE (std::signbit (toDouble ("-0")));
    ASSERT_EQ (toDouble ("0.1"), 0.1);
    ASSERT_EQ (toDouble ("-123.456"), -123.456);
    ASSERT_EQ (toDouble ("999999999999999"), 999999999999999.0);
    ASSERT_EQ (toDouble ("3.141592653589793238"), 3.141592653589793238);
    ASSERT_EQ (toDouble ("1.5E+3"), 1500.0);
    ASSERT_EQ (toDouble ("2.2250738585072014e-308"), 2.2250738585072014e-308);
    ASSERT_EQ (toDouble ("5e-324"), 5e-324);
    ASSERT_TRUE (std::isinf (toDouble ("1e999")));

    // The result does not depend on the locale.
    const char* locales[] = { "de_DE.UTF-8", "fr_FR.UTF-8", "fa_IR.UTF-8", "German" };
    for (const char* name : locales)
    {
        if (std::setlocale (LC_NUMERIC, name) != nullptr)
        {
            ASSERT_EQ (toDouble ("1234.5678901234567890"), 1234.5678901234567890);
            ASSERT_EQ (toDouble ("-1.5e100"), -1.5e100);
            ASSERT_EQ (toDouble ("15e100"), 15e100);
            std::setlocale (LC_NUMERIC, "C");
        }
    }
}

static std::string
describeUtf16 (const std::u16string& json)
{
    Utf16MemorySource source (json.data (), json.size ());
    const std::string expected = describe (source, false);
    for (std::size_t size = 1; size <= 3; ++size)
    {
        Utf16ChunkSource chunks (json, size);
        ASSERT_EQ (describe (chunks, false), expected);
    }
    return expected;
}

// Compare the conversion of numbers with strtod ().
static void
testRandomDoubles ()
{
    std::uint64_t state = 88172645463325252ull;
    const auto random = [&] (std::uint64_t limit)
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state % limit;
    };
    for (int i = 0; i < 200000; ++i)
    {
        // Up to 21 digits, with a decimal point and an exponent.
        std::string digits = std::to_string (random (~static_cast<std::uint64_t> (0)));
        digits = digits.substr (0, 1 + random (20));
        if (digits[0] == '0')
        {
            digits = "1" + digits;
        }
        std::string text = random (2) ? "-" : "";
        switch (random (3))
        {
            case 0:
                text += digits;
                break;
            case 1:
                text += "0." + std::string (random (6), '0') + digits;
                break;
            default:
                text += digits.substr (0, 1) + "." + digits;
                break;
        }
        if (random (2))
        {
            text += "e" + std::to_string (static_cast<int> (random (random (4) ? 60 : 700)) - (random (2) ? 30 : 350));
        }
        const double expected = std::strtod (text.c_str (), nullptr);
        ASSERT_EQ (toDouble (text.c_str ()), expected);
        ASSERT_EQ (cookjson::DoubleConverter::convertSlowly (text.data (), text.data () + text.size ()), expected);
    }

    // Numbers in the middle of two doubles are rounded to the even one.
    ASSERT_EQ (toDouble ("9007199254740993"), 9007199254740992.0);
    ASSERT_EQ (toDouble ("9007199254740995"), 9007199254740996.0);
    ASSERT_EQ (toDouble ("9007199254740993.0000000000000000000001"), 9007199254740994.0);
    ASSERT_EQ (toDouble ("4503599627370496.5"), 4503599627370496.0);
    ASSERT_EQ (toDouble ("4503599627370497.5"), 4503599627370498.0);
    ASSERT_EQ (toDouble ("9999999999999999999"), 1e19);
    ASSERT_EQ (toDouble ("18014398509481983"), 18014398509481984.0);
    ASSERT_EQ (toDouble ("1e23"), 1e23);
    ASSERT_EQ (toDouble ("0.000e999999999999999999999"), 0.0);
    ASSERT_EQ (toDouble ("1e-999999999999999999999"), 0.0);
}

// Get the digits of (2 * n + 1) * 2^-1075, which is in the middle of two
// doubles.  They are after 1075 decimal places.
static std::string
getMiddle (std::uint64_t n)
{
    // This is (2 * n + 1) * 5^1075, with the lowest digit first.
    std::string digits;
    for (std::uint64_t value = 2 * n + 1; value != 0; value /= 10)
    {
        digits.push_back (static_cast<char> (value % 10));
    }
    for (int i = 0; i < 1075; ++i)
    {
        int carry = 0;
        for (char& digit : digits)
        {
            carry += digit * 5;
            digit = static_cast<char> (carry % 10);
            carry /= 10;
        }
        if (carry != 0)
        {
            digits.push_back (static_cast<char> (carry));
        }
    }
    std::string result;
    for (std::size_t i = digits.size (); i != 0; --i)
    {
        result.push_back (static_cast<char> ('0' + digits[i - 1]));
    }
    return result;
}

static void
testLongDoubles ()
{
    // All digits count, up to the last one.
    const std::uint64_t most = (static_cast<std::uint64_t> (1) << 53) - 1;
    for (const std::uint64_t n : { static_cast<std::uint64_t> (0), static_cast<std::uint64_t> (1),
                                   static_cast<std::uint64_t> (12345678), most - 1, most })
    {
        const std::string digits = getMiddle (n);
        ASSERT_TRUE (digits.size () > 750 && digits.size () <= 768);
        const double below = std::ldexp (static_cast<double> (n), -1074);
        const double above = std::ldexp (static_cast<double> (n + 1), -1074);
        const double even = n % 2 == 0 ? below : above;

        ASSERT_EQ (toDouble ((digits + "e-1075").c_str ()), even);
        ASSERT_EQ (toDouble (("0." + std::string (1075 - digits.size (), '0') + digits).c_str ()), even);
        ASSERT_EQ (toDouble ((digits.substr (0, 5) + "." + digits.substr (5) + "e" +
                              std::to_string (static_cast<int> (digits.size ()) - 5 - 1075)).c_str ()), even);
        for (const std::size_t zeros : std::initializer_list<std::size_t> { 0, 5, 100, 100000 })
        {
            const std::string more = digits + "." + std::string (zeros, '0');
            ASSERT_EQ (toDouble ((more + "0e-1075").c_str ()), even);
            ASSERT_EQ (toDouble ((more + "1e-1075").c_str ()), above);
        }
        std::string less = digits;
        ASSERT_EQ (less.back (), '5');
        less.back () = '4';
        ASSERT_EQ (toDouble ((less + std::string (100000, '9') + "e-101075").c_str ()), below);
    }

    // A long number can have the opposite exponent.
    const std::string zeros (100000, '0');
    ASSERT_EQ (toDouble (("15" + zeros + "e-100001").c_str ()), 1.5);
    ASSERT_EQ (toDouble (("-0." + zeros + "15e100001").c_str ()), -1.5);
    ASSERT_EQ (toDouble (("1." + zeros + "e100").c_str ()), 1e100);
    ASSERT_TRUE (std::isinf (toDouble (("1" + zeros).c_str ())));
    ASSERT_EQ (toDouble (("0." + zeros + "1").c_str ()), 0.0);
    ASSERT_EQ (toDouble ("1.7976931348623157e308"), (std::numeric_limits<double>::max) ());
    ASSERT_TRUE (std::isinf (toDouble ("-1e99999999999999999999999999")));
    ASSERT_EQ (toDouble ("-0.0e10010"), 0.0);
    ASSERT_TRUE (std::signbit (toDouble ("-0.0e10010")));
    ASSERT_EQ (toDouble ("1.5E+100"), 1.5e100);
    ASSERT_EQ (toDouble ("1.5E-100"), 1.5e-100);

    // The last digit that is kept can be any one.
    for (char last = '0'; last <= '9'; ++last)
    {
        const std::string text = "1" + std::string (766, '0') + last + "1";
        ASSERT_EQ (toDouble ((text + "e-768").c_str ()), 1.0);
    }
}

// Put tokens at every position relative to the blocks that are read at once.
static void
testBlocks ()
{
    for (std::size_t i = 0; i < 20; ++i)
    {
        const std::string text (i, 'a');
        ASSERT_EQ (parseString ("\"" + text + "\""), text);
        ASSERT_EQ (parseString ("\"" + text + "\\n" + text + "\\u00e9\\ud83d\\ude00" + text + "\""),
                   text + "\n" + text + "\xc3\xa9\xf0\x9f\x98\x80" + text);
        // Characters that differ from the special ones by one bit or by one.
        ASSERT_EQ (parseString ("\"" + text + "!#[] \x7f\xc2\xa2\xc3\x9c\""), text + "!#[] \x7f\xc2\xa2\xc3\x9c");
        for (int ch = 0; ch < 0x20; ++ch)
        {
            ASSERT_TRUE (!isValid ("\"" + text + static_cast<char> (ch) + "aaaaaaaaaaaaaaaa\""));
        }
        ASSERT_TRUE (!isValid ("\"" + text + "\\u00g0aaaaaaaaaaaaaaaa\""));
        ASSERT_TRUE (!isValid ("\"" + text + "\\ud83d\\u0041aaaaaaaaaaaaaaaa\""));

        const std::string spaces (i, ' ');
        const std::string offset = std::to_string (i + 2);
        ASSERT_EQ (parse ("[\n" + spaces + "1]"),
                   "START_ARRAY@1:1:0\nVALUE_NUMBER@2:" + std::to_string (i + 1) + ":" + offset +
                   "=1\nEND_ARRAY@2:" + offset + ":" + std::to_string (i + 3) + "\n");
        ASSERT_TRUE (isValid ("[\r\n" + spaces + "\t 1 ,\n\n" + spaces + "2" + spaces + "]\n" + spaces));
    }
}

// Mix objects and arrays, deeper than the levels that are in one integer.
static void
testNesting ()
{
    for (std::size_t depth : { 1u, 63u, 64u, 65u, 127u, 128u, 129u, 200u })
    {
        std::string open;
        std::string close;
        for (std::size_t i = 0; i < depth; ++i)
        {
            const bool isObject = i * i % 7 < 3;
            open += isObject ? "{\"a\":" : "[";
            close.insert (0, isObject ? ",\"b\":1}" : ",1]");
        }
        ASSERT_TRUE (isValid (open + "0" + close));
        // Close one of the levels with the wrong bracket.
        for (std::size_t i = 0; i < close.size (); ++i)
        {
            if (close[i] == '}' || close[i] == ']')
            {
                std::string wrong = close;
                wrong[i] = close[i] == '}' ? ']' : '}';
                const std::string json = open + "0" + wrong;
                MemorySource whole (json.data (), json.size ());
                ASSERT_TRUE (describe (whole, false).find ("error ") != std::string::npos);
            }
        }
    }
}

static void
testUtf16 ()
{
    // Strings without escapes refer to the input, like in UTF-8.
    const char16_t* json = u"{\"caf\u00e9\": \"\\ud83d\\ude00\\u4e2d\"}";
    {
        Utf16MemorySource source (json);
        Utf16Reader reader (source);
        reader.next ();
        reader.next ();
        ASSERT_TRUE (reader.getString () == u"caf\u00e9");
        ASSERT_TRUE (reader.getString ().data () == json + 2);
        reader.next ();
        ASSERT_TRUE (reader.getString () == u"\U0001f600\u4e2d");
        ASSERT_EQ (reader.getString ().size (), 3u);

        std::u16string str;
        reader.getString (str);
        ASSERT_TRUE (str == u"\U0001f600\u4e2d");
        ASSERT_TRUE (reader.next () == Event::END_OBJECT);
        reader.finish ();
    }

    // Long tokens grow the buffer.
    {
        const std::u16string value = u"\u4e2d" + std::u16string (100000, u'\u00e9');
        const std::u16string text = u"\"\\u4e2d" + value.substr (1) + u"\"";
        Utf16MemorySource source (text.data (), text.size ());
        Utf16Reader reader (source);
        reader.next ();
        std::u16string str;
        reader.getString (str);
        ASSERT_TRUE (str == value);
    }

    // Positions are in code units.
    ASSERT_EQ (describeUtf16 (u"[\"\U0001f600\u4e2d\", x]"),
               "START_ARRAY@1:1:0\n"
               "VALUE_STRING@1:2:1=\xf0\x9f\x98\x80\xe4\xb8\xad\n"
               "error line 1, column 9, offset 8: unexpected character 'x'\n");

    // The low byte of these code units is a quote, a backslash, a control
    // character, or NUL.
    ASSERT_EQ (describeUtf16 (u"\"\u0122\u015c\u010a\u0100\""),
               "VALUE_STRING@1:1:0=\xc4\xa2\xc5\x9c\xc4\x8a\xc4\x80\n");
    // The low byte of these is [, 1, and a space.
    ASSERT_EQ (describeUtf16 (u"\u015b"), "error line 1, column 1, offset 0: unexpected code unit 0x015b\n");
    ASSERT_EQ (describeUtf16 (u"\u0131"), "error line 1, column 1, offset 0: unexpected code unit 0x0131\n");
    ASSERT_EQ (describeUtf16 (u"\u0120[]"), "error line 1, column 1, offset 0: unexpected code unit 0x0120\n");

    // A byte order mark is skipped, but not one in the wrong byte order.
    ASSERT_EQ (describeUtf16 (u"\ufeff1"), "VALUE_NUMBER@1:1:1=1\n");
    ASSERT_EQ (describeUtf16 (std::u16string (1, static_cast<char16_t> (0xfffe)) + u"1"),
               "error line 1, column 1, offset 0: unexpected code unit 0xfffe\n");
    // This is not the end of the input.
    ASSERT_EQ (describeUtf16 (std::u16string (1, static_cast<char16_t> (0xffff))),
               "error line 1, column 1, offset 0: unexpected code unit 0xffff\n");
}

static void
testState ()
{
    MemorySource source ("[1]");
    Reader reader (source);

    auto fails = [&] (void (*function) (Reader&))
    {
        try
        {
            function (reader);
        }
        catch (const JsonException& ex)
        {
            return ex.getError () == JsonError::STATE;
        }
        return false;
    };

    ASSERT_TRUE (fails ([] (Reader& p) { p.getString (); }));
    ASSERT_EQ (reader.getDepth (), 0u);
    reader.next ();
    ASSERT_EQ (reader.getDepth (), 1u);
    ASSERT_TRUE (fails ([] (Reader& p) { p.getInt (); }));
    ASSERT_TRUE (fails ([] (Reader& p) { p.getDouble (); }));
    ASSERT_TRUE (fails ([] (Reader& p) { p.isIntegralNumber (); }));
    ASSERT_TRUE (fails ([] (Reader& p) { p.finish (); }));
    reader.next ();
    ASSERT_TRUE (reader.isIntegralNumber ());
    reader.next ();
    ASSERT_TRUE (!reader.hasNext ());
    ASSERT_TRUE (fails ([] (Reader& p) { p.next (); }));
    reader.finish ();
    reader.finish ();

    // It stays failed after finish () fails.
    MemorySource more ("[] x");
    Reader failed (more);
    failed.next ();
    failed.next ();
    try
    {
        failed.finish ();
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (ex.getError () == JsonError::SYNTAX);
    }
    try
    {
        failed.finish ();
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (ex.getError () == JsonError::STATE);
    }

    // finish () can replace the chunk with the text of the root value.
    std::istringstream stream ("1234567        ");
    cookjson::StreamSource<> chunks (stream, 8);
    JsonReader<cookjson::StreamSource<> > number (chunks);
    number.next ();
    ASSERT_EQ (number.getInt<int> (), 1234567);
    number.finish ();
    ASSERT_TRUE (number.getEvent () == Event::NONE);
    try
    {
        number.getInt<int> ();
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (ex.getError () == JsonError::STATE);
    }
}

enum class Skip { VALUE, OBJECT, ARRAY };

// Skip something at an event, and describe what follows.
template<class Source, class Char>
static std::string
skipAt (const std::basic_string<Char>& json, int events, Skip skip)
{
    Source source (json.data (), json.size ());
    JsonReader<Source> reader (source);
    std::ostringstream out;
    try
    {
        for (int i = 0; i < events; ++i)
        {
            reader.next ();
        }
        switch (skip)
        {
            case Skip::VALUE:   reader.skipValue ();    break;
            case Skip::OBJECT:  reader.skipObject ();   break;
            case Skip::ARRAY:   reader.skipArray ();    break;
        }
        out << getEventName (reader.getEvent ()) << ' ' << reader.getDepth ();
        if (reader.hasNext ())
        {
            out << ' ' << getEventName (reader.next ());
        }
        else
        {
            reader.finish ();
        }
    }
    catch (const JsonException& ex)
    {
        ASSERT_EQ (reader.hasNext (), ex.getError () == JsonError::STATE && reader.getEvent () != Event::NONE);
        out << "error " << static_cast<int> (ex.getError ());
    }
    return out.str ();
}

static std::string
skipAt (const std::string& json, int events, Skip skip = Skip::VALUE)
{
    const std::string result = skipAt<MemorySource> (json, events, skip);
    ASSERT_EQ (skipAt<Utf16MemorySource> (toUtf16 (json), events, skip), result);
    return result;
}

static void
testSkipValue ()
{
    const std::string syntaxError = "error " + std::to_string (static_cast<int> (JsonError::SYNTAX));
    const std::string endError = "error " + std::to_string (static_cast<int> (JsonError::UNEXPECTED_EOF));
    const std::string stateError = "error " + std::to_string (static_cast<int> (JsonError::STATE));

    const std::string json = "{\"a\": {\"b\": [1, {}], \"c\": {\"d\": 2}}, \"e\": [[3], 4]}";
    // before the first event, and at the root
    ASSERT_EQ (skipAt (json, 0), "END_OBJECT 0");
    ASSERT_EQ (skipAt (json, 1), "END_OBJECT 0");
    // at a key, and at its value
    ASSERT_EQ (skipAt (json, 2), "END_OBJECT 1 KEY_NAME");
    ASSERT_EQ (skipAt (json, 3), "END_OBJECT 1 KEY_NAME");
    ASSERT_EQ (skipAt (json, 4), "END_ARRAY 2 KEY_NAME");
    ASSERT_EQ (skipAt (json, 5), "END_ARRAY 2 KEY_NAME");
    // at a number, and at an empty object
    ASSERT_EQ (skipAt (json, 6), "VALUE_NUMBER 3 START_OBJECT");
    ASSERT_EQ (skipAt (json, 7), "END_OBJECT 3 END_ARRAY");
    // at the end of an object and an array
    ASSERT_EQ (skipAt (json, 8), stateError);
    ASSERT_EQ (skipAt (json, 9), stateError);

    ASSERT_EQ (skipAt ("12", 0), "VALUE_NUMBER 0");
    ASSERT_EQ (skipAt ("{\"a\": null, \"b\": 1}", 2), "VALUE_NULL 1 KEY_NAME");
    ASSERT_EQ (skipAt (std::string (1000, '[') + std::string (1000, ']'), 1), "END_ARRAY 0");

    // Errors in the value are found.
    ASSERT_EQ (skipAt ("[[1, 01], 2]", 2), syntaxError);
    ASSERT_EQ (skipAt ("[[1, {\"a\": \"\\x\"}], 2]", 2), syntaxError);
    ASSERT_EQ (skipAt ("[[1, 2}, 2]", 2), syntaxError);
    ASSERT_EQ (skipAt ("[[1, 2", 2), endError);
    ASSERT_EQ (skipAt ("", 0), endError);

    // The rest of the object or array that the reader is in
    const std::string mixed = "[1, {\"a\": 2, \"b\": [3, {}, 4], \"c\": 5}, 6, [7]]";
    ASSERT_EQ (skipAt (mixed, 0, Skip::OBJECT), "NONE 0 START_ARRAY");
    ASSERT_EQ (skipAt (mixed, 0, Skip::ARRAY), "NONE 0 START_ARRAY");
    ASSERT_EQ (skipAt (mixed, 1, Skip::OBJECT), "START_ARRAY 1 VALUE_NUMBER");
    ASSERT_EQ (skipAt (mixed, 1, Skip::ARRAY), "END_ARRAY 0");
    ASSERT_EQ (skipAt (mixed, 2, Skip::ARRAY), "END_ARRAY 0");
    for (int events = 3; events <= 6; ++events)
    {
        // {, "a", 2 and "b"
        ASSERT_EQ (skipAt (mixed, events, Skip::OBJECT), "END_OBJECT 1 VALUE_NUMBER");
    }
    ASSERT_EQ (skipAt (mixed, 5, Skip::ARRAY), "VALUE_NUMBER 2 KEY_NAME");
    ASSERT_EQ (skipAt (mixed, 8, Skip::ARRAY), "END_ARRAY 2 KEY_NAME");
    ASSERT_EQ (skipAt (mixed, 8, Skip::OBJECT), "VALUE_NUMBER 3 START_OBJECT");
    // after the end of the inner {}, the reader is in the array
    ASSERT_EQ (skipAt (mixed, 10, Skip::OBJECT), "END_OBJECT 3 VALUE_NUMBER");
    ASSERT_EQ (skipAt (mixed, 10, Skip::ARRAY), "END_ARRAY 2 KEY_NAME");
    // the last event
    ASSERT_EQ (skipAt ("[]", 2, Skip::ARRAY), "END_ARRAY 0");
    ASSERT_EQ (skipAt ("{}", 2, Skip::OBJECT), "END_OBJECT 0");
    ASSERT_EQ (skipAt ("[1, 01]", 2, Skip::ARRAY), syntaxError);
    ASSERT_EQ (skipAt ("{\"a\": 1", 2, Skip::OBJECT), endError);
    // deeper than the 64 levels that are in one integer
    ASSERT_EQ (skipAt ("{\"a\": " + std::string (64, '[') + std::string (64, ']') + ", \"b\": 1}", 130, Skip::OBJECT),
               "END_OBJECT 0");

    // There is nothing to skip after finish ().
    MemorySource source ("1");
    Reader reader (source);
    reader.next ();
    reader.finish ();
    try
    {
        reader.skipValue ();
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (ex.getError () == JsonError::STATE);
    }
}

// StringRef has some functions that the reader does not use.
static void
testStringRef ()
{
    using cookjson::StringRef;
    using cookjson::Utf16StringRef;

    ASSERT_TRUE (StringRef (nullptr, 0) == StringRef (""));
    ASSERT_TRUE (StringRef ("") == StringRef (nullptr, 0));
    ASSERT_TRUE (StringRef (nullptr, 0) != StringRef ("a"));
    ASSERT_TRUE ((!std::is_constructible<StringRef, std::nullptr_t>::value));

#if COOKJSON_HAS_STRING_VIEW
    const std::string_view view = StringRef ("a\0bcd", 3);
    ASSERT_TRUE (view == std::string_view ("a\0b", 3));
    const std::u16string_view view16 = Utf16StringRef (u"a\0bcd", 3);
    ASSERT_TRUE (view16 == std::u16string_view (u"a\0b", 3));
#endif
}

// An escape sequence that the input ends in is not the same as a wrong one.
static void
testIncompleteEscape ()
{
    const std::string json = "\"\\ud83d\\ude00\"";
    for (std::size_t size = 1; size < json.size (); ++size)
    {
        MemorySource source (json.data (), size);
        Reader reader (source);
        try
        {
            reader.next ();
            ASSERT_TRUE (false);
        }
        catch (const JsonException& ex)
        {
            ASSERT_TRUE (ex.getError () == JsonError::UNEXPECTED_EOF);
            ASSERT_EQ (ex.getLocation ().offset, size);
        }
    }
}

template<class Source, class Char>
static void
testMemory (const std::basic_string<Char>& simple, const std::basic_string<Char>& large)
{
    typedef TestAllocator<int> Allocator;   // has to be rebound
    typedef JsonReader<Source, Allocator> TestReader;

    Heap heap = { 0, 0, 10000000 };

    // Strings without escapes refer to the input, and nothing is allocated
    // for them.
    {
        Source source (simple.data (), simple.size ());
        TestReader reader (source, Allocator (heap));
        reader.next ();
        ASSERT_TRUE (reader.getString ().data () == simple.data () + 1);
        ASSERT_EQ (reader.getString ().size (), simple.size () - 2);
        ASSERT_EQ (heap.count, 0u);
    }

    // Long tokens and deep nesting use the allocator, and free everything.
    {
        Source source (large.data (), large.size ());
        TestReader reader (source, Allocator (heap));
        while (reader.hasNext ())
        {
            const Event event = reader.next ();
            if (event == Event::VALUE_STRING)
            {
                ASSERT_EQ (reader.getDepth (), 3000u);
                ASSERT_EQ (reader.getString ().size (), 100001u);
                ASSERT_TRUE (heap.bytes >= 100001 * sizeof (Char));
            }
            else if (event == Event::VALUE_NUMBER)
            {
                // This also needs a buffer.
                const std::size_t count = heap.count;
                ASSERT_EQ (reader.getDouble (), 0.1234567890123456789012345678901234567890);
                ASSERT_EQ (heap.count, count);
            }
        }
    }
    ASSERT_EQ (heap.count, 0u);
    ASSERT_EQ (heap.bytes, 0u);

    // The reader reports when there is not enough memory.
    {
        heap.limit = 20000;
        Source source (large.data (), large.size ());
        TestReader reader (source, Allocator (heap));
        bool failed = false;
        try
        {
            while (reader.hasNext ())
            {
                reader.next ();
            }
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        ASSERT_TRUE (failed);
        ASSERT_TRUE (!reader.hasNext ());
    }
    ASSERT_EQ (heap.count, 0u);
}

static void
testMemory ()
{
    const std::string simple = "\"" + std::string (1000, 'a') + "\"";
    const std::string large = std::string (3000, '[') +
                              "0.1234567890123456789012345678901234567890, \"\\n" +
                              std::string (100000, 'x') + "\"" + std::string (3000, ']');
    testMemory<MemorySource> (simple, large);
    testMemory<Utf16MemorySource> (toUtf16 (simple), toUtf16 (large));

    // The sources allocate their buffer.
    Heap heap = { 0, 0, 1000 };
    {
        std::istringstream stream ("[1, 2]");
        cookjson::StreamSource<TestAllocator<char> > source (stream, 4, TestAllocator<char> (heap));
        ASSERT_TRUE (heap.count > 0);
        ASSERT_EQ (describe (source, false), parse ("[1, 2]"));
    }
    ASSERT_EQ (heap.count, 0u);
}

static void
testLocation ()
{
    MemorySource source ("[1,\n  x]");
    JsonReader<MemorySource> reader (source);
    reader.next ();
    reader.next ();
    try
    {
        reader.next ();
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        ASSERT_EQ (ex.getLocation ().line, 2u);
        ASSERT_EQ (ex.getLocation ().column, 3u);
        ASSERT_EQ (ex.getLocation ().offset, 6u);
    }
}

// Reading from a file that is only open for writing fails.
template<class Source>
static void
testReadError ()
{
    const char* path = "test_reader.tmp";
    std::FILE* file = std::fopen (path, "wb");
    ASSERT_TRUE (file != nullptr);
    JsonError error = JsonError::SYNTAX;
    try
    {
        Source source (file);
        JsonReader<Source> reader (source);
        reader.next ();
    }
    catch (const JsonException& ex)
    {
        error = ex.getError ();
    }
    std::fclose (file);
    std::remove (path);
    ASSERT_TRUE (error == JsonError::IO);
}

// Write bytes to a file, and describe it as UTF-16.
static std::string
describeUtf16File (const std::string& bytes, std::size_t bufferSize)
{
    const char* path = "test_reader.tmp";
    std::FILE* file = std::fopen (path, "wb");
    ASSERT_TRUE (file != nullptr);
    ASSERT_EQ (std::fwrite (bytes.data (), 1, bytes.size (), file), bytes.size ());
    std::fclose (file);

    file = std::fopen (path, "rb");
    ASSERT_TRUE (file != nullptr);
    std::string result;
    {
        cookjson::Utf16FileSource<> source (file, bufferSize);
        result = describe (source, false);
    }
    std::fclose (file);
    std::remove (path);
    return result;
}

static void
testUtf16Bytes ()
{
    const std::u16string json = u"{\"caf\u00e9\": [\"\U0001f600 \u4e00\", 12]}";
    for (const std::u16string& text : { json, u"\ufeff" + json })
    {
        Utf16MemorySource source (text.data (), text.size ());
        const std::string expected = describe (source, false);
        ASSERT_TRUE (expected.find ("error") == std::string::npos);
        for (const bool bigEndian : { false, true })
        {
            const std::string bytes = toBytes (text, bigEndian);
            for (const std::size_t size : std::initializer_list<std::size_t> { 0, 1, 2, 3, 7, 8192 })
            {
                ASSERT_EQ (describeUtf16File (bytes, size), expected);
            }

            // An incomplete code unit, also as the whole input
            for (const std::size_t size : std::initializer_list<std::size_t> { 1, 2, 3, 8192 })
            {
                const std::string error = "error the input ends inside of a UTF-16 code unit\n";
                const std::string result = describeUtf16File (bytes + " ", size);
                ASSERT_TRUE (result.size () > error.size ());
                ASSERT_EQ (result.substr (result.size () - error.size ()), error);
                ASSERT_EQ (describeUtf16File ("[", size), error);
            }
        }
    }
    ASSERT_EQ (describeUtf16File ("", 8192), "error line 1, column 1, offset 0: unexpected end of input\n");

    // The buffer uses the allocator.
    Heap heap = { 0, 0, 1000 };
    {
        std::istringstream stream (toBytes (json, true));
        cookjson::Utf16StreamSource<TestAllocator<int> > source (stream, 100, TestAllocator<int> (heap));
        ASSERT_EQ (heap.bytes, 100u);
        JsonReader<cookjson::Utf16StreamSource<TestAllocator<int> > > reader (source);
        const cookjson::Utf16JsonValue value = cookjson::readValue (reader);
        reader.finish ();
        ASSERT_EQ (value[u"caf\u00e9"][1].getInt<int> (), 12);
    }
    ASSERT_EQ (heap.count, 0u);

    std::istringstream missing;
    missing.setstate (std::ios::failbit);
    cookjson::Utf16StreamSource<> missingSource (missing);
    ASSERT_EQ (describe (missingSource, false), "error cannot read the input stream\n");
}

// The buffer of a stream that breaks after some text.
struct BrokenBuffer : std::streambuf
{
    explicit BrokenBuffer (std::string& text) { setg (&text[0], &text[0], &text[0] + text.size ()); }

    int_type underflow () override { throw std::runtime_error ("broken"); }
};

// Streams can throw their own exceptions, also at the end of the input.
static void
testStreamExceptions ()
{
    const std::string json = "[1, \"caf\\u00e9\"]";
    const std::string bytes = toBytes (u"[1, \"caf\\u00e9\"]", false);
    MemorySource memory (json.data (), json.size ());
    const std::string expected = describe (memory, true);
    // The first ones end with a full buffer, and the last one does not.
    for (const std::size_t size : { std::size_t (1), std::size_t (2), json.size (), bytes.size (), std::size_t (1000) })
    {
        std::istringstream stream (json);
        stream.exceptions (std::ios::failbit | std::ios::badbit | std::ios::eofbit);
        cookjson::StreamSource<> source (stream, size);
        ASSERT_EQ (describe (source, true), expected);

        std::istringstream stream16 (bytes);
        stream16.exceptions (std::ios::failbit | std::ios::badbit);
        cookjson::Utf16StreamSource<> source16 (stream16, size);
        ASSERT_EQ (describe (source16, true), expected);
    }

    for (const bool throws : { false, true })
    {
        std::string text = "[1, ";
        BrokenBuffer buffer (text);
        std::istream stream (&buffer);
        if (throws)
        {
            stream.exceptions (std::ios::failbit | std::ios::badbit);
        }
        cookjson::StreamSource<> source (stream);
        const std::string result = describe (source, false);
        const std::string error = "error cannot read the input stream\n";
        ASSERT_TRUE (result.size () >= error.size ());
        ASSERT_EQ (result.substr (result.size () - error.size ()), error);
    }
}

// The buffer of a stream that throws something else.
struct NumberBuffer : std::streambuf
{
    int_type underflow () override { throw 5; }
};

static void
testOtherException ()
{
    NumberBuffer buffer;
    std::istream stream (&buffer);
    stream.exceptions (std::ios::badbit);
    cookjson::StreamSource<> source (stream);
    JsonReader<cookjson::StreamSource<> > reader (source);
    int thrown = 0;
    try
    {
        reader.next ();
    }
    catch (int number)
    {
        thrown = number;
    }
    ASSERT_EQ (thrown, 5);
}

// Parse the files of the cookjson repository.
static void
testFiles (const std::string& dir)
{
    const char* names[] =
    {
        "binary", "binary2", "comment", "comment2", "complex1", "complex1_pretty", "data3", "double",
        "empty", "emptystring", "large", "long", "nested1", "nested2", "number", "number2", "number3",
        "number4", "string", "string2", "string3", "string4", "types"
    };
    for (const char* name : names)
    {
        const std::string path = dir + "/" + name + ".json";
        std::ifstream stream (path.c_str (), std::ios::binary);
        std::ostringstream content;
        content << stream.rdbuf ();
        const std::string json = content.str ();
        ASSERT_TRUE (!json.empty ());

        MemorySource source (json.data (), json.size ());
        const std::string expected = describe (source, true);
        // The first event can be the error.
        const std::size_t error = ("\n" + expected).find ("\nerror ");
        if (error != std::string::npos)
        {
            std::cerr << path << ": " << expected.substr (error) << std::endl;
            std::exit (1);
        }

        std::u16string json16;
        ASSERT_TRUE (toUtf16 (json, json16));
        Utf16MemorySource source16 (json16.data (), json16.size ());
        MemorySource again (json.data (), json.size ());
        ASSERT_EQ (describe (source16, true, false), describe (again, true, false));

        stream.clear ();
        stream.seekg (0);
        cookjson::StreamSource<> streamSource (stream, 1000);
        ASSERT_EQ (describe (streamSource, true), expected);

        std::FILE* file = std::fopen (path.c_str (), "rb");
        ASSERT_TRUE (file != nullptr);
        cookjson::FileSource<> fileSource (file);
        ASSERT_EQ (describe (fileSource, true), expected);
        std::fclose (file);
    }

    std::ifstream missing ((dir + "/missing").c_str ());
    cookjson::StreamSource<> missingSource (missing);
    ASSERT_EQ (describe (missingSource, false), "error cannot read the input stream\n");

    // A literal that is wrong with more text after it, from a stream and a file
    const std::string wrong = "[nulx, 1]";
    MemorySource wrongMemory (wrong.data (), wrong.size ());
    const std::string wrongExpected = describe (wrongMemory, true);
    ASSERT_TRUE (wrongExpected.find ("error ") != std::string::npos);
    std::istringstream wrongStream (wrong);
    cookjson::StreamSource<> wrongStreamSource (wrongStream);
    ASSERT_EQ (describe (wrongStreamSource, true), wrongExpected);
    const char* path = "test_reader.tmp";
    std::FILE* wrongFile = std::fopen (path, "wb");
    ASSERT_TRUE (wrongFile != nullptr);
    ASSERT_EQ (std::fwrite (wrong.data (), 1, wrong.size (), wrongFile), wrong.size ());
    std::fclose (wrongFile);
    wrongFile = std::fopen (path, "rb");
    ASSERT_TRUE (wrongFile != nullptr);
    {
        cookjson::FileSource<> wrongFileSource (wrongFile);
        ASSERT_EQ (describe (wrongFileSource, true), wrongExpected);
    }
    std::fclose (wrongFile);
    std::remove (path);
}

int
main (int argc, const char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: " << argv[0] << " [test data directory]" << std::endl;
        return 1;
    }
    testEvents ();
    testStrings ();
    testErrors ();
    testEncoding ();
    testComments ();
    testTrailingCommas ();
    testNanAndInfinity ();
    testEscapedApostrophe ();
    testIntegers ();
    testDoubles ();
    testRandomDoubles ();
    testLongDoubles ();
    testBlocks ();
    testNesting ();
    testUtf16 ();
    testState ();
    testSkipValue ();
    testStringRef ();
    testIncompleteEscape ();
    testMemory ();
    testLocation ();
    testReadError<cookjson::FileSource<> > ();
    testReadError<cookjson::Utf16FileSource<> > ();
    testUtf16Bytes ();
    testStreamExceptions ();
    testOtherException ();
    testFiles (argv[1]);
    std::cout << "All tests passed." << std::endl;
    return 0;
}
