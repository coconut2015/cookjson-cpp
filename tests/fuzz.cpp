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

// Checks that the parts of the library agree on any input.  The first byte
// selects what is checked, and the rest is the input.
//
// Built with -fsanitize=fuzzer and COOKJSON_LIBFUZZER, it is a target for
// libFuzzer.  Otherwise it has its own main (), which changes the inputs at
// random a number of times, starting from some documents and the files of a
// directory:
//
//     fuzz [iterations [directory [seed]]]

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <cookjson.h>

using cookjson::Event;
using cookjson::JsonError;
using cookjson::JsonException;
using cookjson::JsonReader;
using cookjson::JsonValue;
using cookjson::JsonWriter;
using cookjson::MemorySource;
using cookjson::StringOutput;

#define CHECK(condition) \
    do \
    { \
        if (!(condition)) \
        { \
            fail (#condition, __LINE__); \
        } \
    } \
    while (false)

static std::string g_input;     // for the message of a failure

[[noreturn]] static void
fail (const char* condition, int line)
{
    std::cerr << "fuzz.cpp:" << line << ": failed: " << condition << "\ninput (" << g_input.size () << " bytes):";
    for (const char ch : g_input)
    {
        char hex[4];
        std::snprintf (hex, sizeof (hex), " %02x", static_cast<unsigned int> (static_cast<unsigned char> (ch)));
        std::cerr << hex;
    }
    std::cerr << std::endl;
    std::abort ();
}

// The options of the reader, from the bits of the first byte.
struct Options
{
    bool comments;
    bool trailingCommas;
    bool nanAndInfinity;
    bool escapedApostrophe;
    bool validateEncoding;

    explicit Options (unsigned char bits)
    : comments ((bits & 1) != 0),
      trailingCommas ((bits & 2) != 0),
      nanAndInfinity ((bits & 4) != 0),
      escapedApostrophe ((bits & 8) != 0),
      validateEncoding ((bits & 16) != 0)
    {
    }

    template<class Reader>
    void
    set (Reader& reader) const
    {
        reader.setAllowComments (comments);
        reader.setAllowTrailingCommas (trailingCommas);
        reader.setAllowNanAndInfinity (nanAndInfinity);
        reader.setAllowEscapedApostrophe (escapedApostrophe);
        reader.setValidateEncoding (validateEncoding);
    }
};

// Gives a text in chunks of a size.
template<class Char>
class ChunkSource
{
public:
    typedef Char char_type;

    ChunkSource (const std::basic_string<Char>& text, std::size_t size) : m_text (text), m_pos (0), m_size (size) {}

    bool
    read (const Char*& begin, const Char*& end)
    {
        const std::size_t size = std::min (m_size, m_text.size () - m_pos);
        begin = m_text.data () + m_pos;
        end = begin + size;
        m_pos += size;
        return size != 0;
    }

private:
    const std::basic_string<Char>&  m_text;
    std::size_t                     m_pos;
    std::size_t                     m_size;
};

// Describe the events of a reader, or its error.  Positions are only in the
// description if they are wanted, since they depend on the encoding.
template<class Source>
static std::string
describe (Source& source, const Options& options, bool positions)
{
    std::ostringstream out;
    JsonReader<Source> reader (source);
    options.set (reader);
    try
    {
        while (reader.hasNext ())
        {
            const Event event = reader.next ();
            out << static_cast<int> (event);
            if (positions)
            {
                out << '@' << reader.getLocation ().offset << ':' << reader.getLocation ().line << ':'
                    << reader.getLocation ().column;
            }
            if (event == Event::KEY_NAME || event == Event::VALUE_STRING || event == Event::VALUE_NUMBER)
            {
                std::basic_string<typename JsonReader<Source>::char_type> text;
                reader.getString (text);
                // Invalid text cannot be converted, so compare the code units.
                out << '=';
                for (const auto unit : text)
                {
                    out << static_cast<unsigned int> (static_cast<typename std::make_unsigned<decltype (unit)>::type> (unit))
                        << ',';
                }
                if (event == Event::VALUE_NUMBER)
                {
                    const double value = reader.getDouble ();
                    out << (std::isnan (value) ? 0 : value) << (reader.isIntegralNumber () ? 'i' : 'd');
                }
            }
            out << '\n';
        }
        reader.finish ();
        CHECK (!reader.hasNext ());
    }
    catch (const JsonException& ex)
    {
        CHECK (!reader.hasNext ());
        CHECK (ex.getError () == JsonError::SYNTAX || ex.getError () == JsonError::UNEXPECTED_EOF);
        out << "error " << static_cast<int> (ex.getError ());
        if (positions)
        {
            out << '@' << ex.getLocation ().offset;
        }
    }
    return out.str ();
}

// Write a value with options, and parse it again.
static JsonValue
writeAndParse (const JsonValue& value, unsigned int indent, bool singleLine,
               bool escapeNonAscii, int places)
{
    std::string json;
    StringOutput output (json);
    JsonWriter<StringOutput> writer (output, indent, (indent & 1) != 0);
    // Numbers that are too large are infinity.
    writer.setWriteNanAndInfinity (true);
    writer.setSingleLineArrays (singleLine);
    writer.setEscapeNonAscii (escapeNonAscii);
    writer.setMaxDecimalPlaces (places);
    writer.write (value);
    writer.finish ();

    MemorySource source (json);
    JsonReader<MemorySource> reader (source);
    reader.setAllowNanAndInfinity (true);
    reader.setValidateEncoding (escapeNonAscii);
    JsonValue copy = cookjson::readValue (reader);
    reader.finish ();
    return copy;
}

// Write a value in one line, also with NaN and infinity.
static std::string
toText (const JsonValue& value)
{
    std::string json;
    StringOutput output (json);
    JsonWriter<StringOutput> writer (output);
    writer.setWriteNanAndInfinity (true);
    writer.write (value);
    writer.finish ();
    return json;
}

// Check that a value has no NaN, which is not equal to itself.
static bool
hasNan (const JsonValue& value)
{
    if (value.isNumber ())
    {
        return std::isnan (value.getDouble ());
    }
    if (value.isArray ())
    {
        return std::any_of (value.getArray ().begin (), value.getArray ().end (), hasNan);
    }
    if (value.isObject ())
    {
        for (const auto& member : value.getObject ())
        {
            if (hasNan (member.getValue ()))
            {
                return true;
            }
        }
    }
    return false;
}

// Read a document in every way, and check that the results are the same.
static void
checkDocument (const std::string& json, const Options& options)
{
    MemorySource whole (json);
    const std::string expected = describe (whole, options, true);
    const std::size_t sizes[] = { 1, 2, 3, 7, 64 };
    for (const std::size_t size : sizes)
    {
        ChunkSource<char> chunks (json, size);
        CHECK (describe (chunks, options, true) == expected);
    }

    // The same events in UTF-16, and in UTF-16 bytes through an AutoSource.
    if (cookjson::isValidText (json.data (), json.data () + json.size ()))
    {
        const std::u16string json16 = cookjson::toUtf16 (json);
        cookjson::Utf16MemorySource source16 (json16);
        std::string result16 = describe (source16, options, false);

        MemorySource whole8 (json);
        std::string expected16 = describe (whole8, options, false);
        // The code units of strings differ, so only compare the rest.
        const auto stripText = [] (std::string text)
        {
            std::string result;
            std::istringstream lines (text);
            std::string line;
            while (std::getline (lines, line))
            {
                const std::size_t equals = line.find ('=');
                result += line.substr (0, equals) + '\n';
            }
            return result;
        };
        CHECK (stripText (result16) == stripText (expected16));

        const bool bom = json.size () >= 3 && json.compare (0, 3, "\xef\xbb\xbf") == 0;
        if (!bom && !json.empty () && static_cast<unsigned char> (json[0]) < 0x80 && json[0] != '\0')
        {
            std::string utf16;
            StringOutput bytes (utf16);
            cookjson::EncodedOutput<StringOutput> encoded (bytes, cookjson::Encoding::UTF16BE);
            encoded.write (json.data (), json.size ());
            MemorySource utf16Source (utf16);
            cookjson::AutoSource<MemorySource> autoSource (utf16Source, 7);
            CHECK (describe (autoSource, options, true) == expected);
            CHECK (autoSource.getEncoding () == cookjson::Encoding::UTF16BE ||
                   expected.find ("error") != std::string::npos);
        }
    }

    if (expected.find ("error") != std::string::npos)
    {
        return;
    }

    // A valid document is written and read as the same value.
    MemorySource source (json);
    JsonReader<MemorySource> reader (source);
    options.set (reader);
    const JsonValue value = cookjson::readValue (reader, 100000);
    reader.finish ();
    const bool nan = hasNan (value);
    const std::string text = toText (value);
    const bool validText = cookjson::isValidText (text.data (), text.data () + text.size ());
    for (unsigned int variant = 0; variant < 8; ++variant)
    {
        const bool escape = (variant & 4) != 0;
        JsonValue copy;
        try
        {
            copy = writeAndParse (value, variant & 3, (variant & 1) != 0, escape, -1);
        }
        catch (const JsonException& ex)
        {
            // Only text that is not valid cannot be escaped.
            CHECK (ex.getError () == JsonError::SYNTAX && escape && !validText);
            continue;
        }
        CHECK (nan || copy == value);
        CHECK (toText (copy) == text || escape);
    }
    // Rounded numbers are still valid JSON.
    writeAndParse (value, 0, false, false, static_cast<int> (json.size () % 20));
}

// Check a double: written, it is read as the same double.
static void
checkDouble (double value)
{
    if (!std::isfinite (value))
    {
        return;
    }
    std::string json;
    StringOutput output (json);
    JsonWriter<StringOutput> writer (output);
    writer.write (value);
    writer.finish ();
    MemorySource source (json);
    JsonReader<MemorySource> reader (source);
    CHECK (reader.next () == Event::VALUE_NUMBER);
    const double copy = reader.getDouble ();
    CHECK (std::memcmp (&copy, &value, sizeof (value)) == 0);
    CHECK (!reader.isIntegralNumber ());
    CHECK (std::strtod (json.c_str (), nullptr) == value);

    // Rounded, it is what printf () writes, unless the shortest digits fit.
    const double magnitude = std::fabs (value);
    if (magnitude >= 1e-3 && magnitude < 1e15)
    {
        for (int places = 0; places < 18; places += 3)
        {
            std::string rounded;
            StringOutput roundedOutput (rounded);
            JsonWriter<StringOutput> roundedWriter (roundedOutput);
            roundedWriter.setMaxDecimalPlaces (places);
            roundedWriter.write (value);
            roundedWriter.finish ();

            const std::size_t point = json.find ('.');
            const bool fits = point != std::string::npos && json.find ('e') == std::string::npos &&
                              json.size () - point - 1 <= static_cast<std::size_t> (places);
            if (fits)
            {
                CHECK (rounded == json);
                continue;
            }
            char printed[64];
            std::snprintf (printed, sizeof (printed), "%.*f", places, value);
            std::string expected (printed);
            if (expected.find ('.') == std::string::npos)
            {
                expected += ".0";
            }
            while (expected.back () == '0' && expected[expected.size () - 2] != '.')
            {
                expected.pop_back ();
            }
            CHECK (rounded == expected);
        }
    }
}

// Check a number: the reader gets what strtod () and strtoll () get.
static void
checkNumber (const std::string& text)
{
    MemorySource source (text);
    JsonReader<MemorySource> reader (source);
    std::string number;
    double value;
    bool integral;
    bool read = true;
    std::int64_t result = 0;
    try
    {
        if (reader.next () != Event::VALUE_NUMBER)
        {
            return;
        }
        reader.getString (number);
        value = reader.getDouble ();
        integral = reader.isIntegralNumber ();
        if (integral)
        {
            try
            {
                result = reader.getInt<std::int64_t> ();
            }
            catch (const JsonException& ex)
            {
                CHECK (ex.getError () == JsonError::RANGE);
                read = false;
            }
        }
        reader.finish ();
    }
    catch (const JsonException&)
    {
        return;
    }
    CHECK (text.find (number) != std::string::npos);
    const double expected = std::strtod (number.c_str (), nullptr);
    CHECK (std::memcmp (&value, &expected, sizeof (value)) == 0);
    if (integral)
    {
        errno = 0;
        const long long integer = std::strtoll (number.c_str (), nullptr, 10);
        CHECK (read == (errno == 0));
        CHECK (!read || result == integer);
    }
}

// Check the JSON Pointer functions on a document.
static void
checkPointers (const std::string& input)
{
    const std::size_t split = input.find ('\n');
    if (split == std::string::npos)
    {
        return;
    }
    JsonValue root;
    try
    {
        root = cookjson::parseJson (input.substr (0, split));
    }
    catch (const JsonException&)
    {
        return;
    }
    std::istringstream pointers (input.substr (split + 1));
    std::string pointer;
    while (std::getline (pointers, pointer))
    {
        const JsonValue before = root;
        try
        {
            JsonValue& created = root.createPointer (pointer);
            CHECK (root.findPointer (pointer) == &created || pointer.find ("/-") != std::string::npos);
            created = 1;
            if (!pointer.empty ())
            {
                CHECK (root.removePointer (pointer) || pointer.find ("/-") != std::string::npos);
            }
        }
        catch (const JsonException& ex)
        {
            CHECK (ex.getError () == JsonError::SYNTAX || ex.getError () == JsonError::STATE ||
                   ex.getError () == JsonError::NOT_FOUND);
            CHECK (root == before);
        }
    }
}

static void
checkInput (const std::uint8_t* data, std::size_t size)
{
    if (size == 0)
    {
        return;
    }
    g_input.assign (reinterpret_cast<const char*> (data), size);
    const std::string input = g_input.substr (1);
    switch (data[0] >> 5)
    {
        case 0:
        case 1:
        case 2:
        case 3:
            checkDocument (input, Options (data[0]));
            break;
        case 4:
        {
            double value = 0;
            std::memcpy (&value, input.data (), std::min (input.size (), sizeof (value)));
            checkDouble (value);
            break;
        }
        case 5:
            checkNumber (input);
            break;
        default:
            checkPointers (input);
            break;
    }
}

#ifdef COOKJSON_LIBFUZZER

extern "C" int
LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    checkInput (data, size);
    return 0;
}

#else

// A small random generator, so that every run is the same.
static std::uint64_t g_seed = 0x9e3779b97f4a7c15ull;

static std::uint64_t
nextRandom ()
{
    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 7;
    g_seed ^= g_seed << 17;
    return g_seed;
}

static std::size_t
nextRandom (std::size_t limit)
{
    return limit == 0 ? 0 : static_cast<std::size_t> (nextRandom () % limit);
}

// Change an input at random.
static void
mutate (std::string& input, const std::vector<std::string>& seeds)
{
    static const char* const pieces[] =
    {
        "{", "}", "[", "]", ",", ":", "\"", "\\", "\\u", "\\ud83d\\ude00", "\\'", "0", "-", "1e", "1.5",
        "e+", "E-", "123456789012345678901234567890", "true", "false", "null", "NaN", "Infinity",
        "-Infinity", "//", "/*", "*/", "\n", " ", "\t", "\xc3\xa9", "\xe4\xb8\xad", "\xf0\x9f\x98\x80",
        "\xff", "\xed\xa0\x80", "\xef\xbb\xbf", "\0", "/", "~0", "~1", "/-", "/0"
    };
    const std::size_t count = 1 + nextRandom (4);
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::size_t pos = nextRandom (input.size () + 1);
        switch (nextRandom (6))
        {
            case 0:     // remove bytes
                input.erase (pos, 1 + nextRandom (8));
                break;
            case 1:     // change a byte
                if (pos < input.size ())
                {
                    input[pos] = static_cast<char> (nextRandom ());
                }
                break;
            case 2:     // add a piece of JSON
            case 3:
            {
                const char* piece = pieces[nextRandom (sizeof (pieces) / sizeof (pieces[0]))];
                input.insert (pos, piece, std::max<std::size_t> (1, std::strlen (piece)));
                break;
            }
            case 4:     // copy a part of the input
            {
                const std::size_t from = nextRandom (input.size () + 1);
                input.insert (pos, input.substr (from, nextRandom (32)));
                break;
            }
            default:    // add a part of a seed
            {
                const std::string& seed = seeds[nextRandom (seeds.size ())];
                const std::size_t from = nextRandom (seed.size () + 1);
                input.insert (pos, seed.substr (from, nextRandom (64)));
                break;
            }
        }
    }
    if (input.size () > 4096)
    {
        input.resize (4096);
    }
}

int
main (int argc, char** argv)
{
    const long iterations = argc > 1 ? std::atol (argv[1]) : 20000;
    if (argc > 3)
    {
        g_seed += std::strtoull (argv[3], nullptr, 10) * 0x2545f4914f6cdd1dull;
    }
    std::vector<std::string> seeds =
    {
        "{\"a\": [1, 2.5, -3e10, true, false, null], \"b\": {\"c\": \"d\\n\\u00e9\"}}",
        "[0, -0, 0.1, 1e308, 5e-324, 123456789012345678, 18446744073709551616, -9223372036854775808]",
        "\"caf\xc3\xa9 \xe4\xb8\xad \xf0\x9f\x98\x80 \\ud83d\\ude00 \\\" \\\\ \\/ \\b\\f\\n\\r\\t\"",
        "/* c */ [1, // d\n 2,]",
        "[NaN, Infinity, -Infinity, \"it\\'s\"]",
        "{\"a\": {\"b\": [[[{}]]]}, \"a\": 1, \"\": \"\", \"m~n\": {\"x/y\": 2}}\n/a/b/0\n/a/b/-\n/m~0n/x~1y\n/z/0/q\n",
        "  \xef\xbb\xbf 12 ",
        "1.7976931348623157e308",
    };
    if (argc > 2)
    {
        // The files of a directory, which have numbered names in the tests.
        const char* names[] = { "complex1.json", "data3.json", "double.json", "large.json", "long.json",
                                "nested1.json", "nested2.json", "number.json", "number2.json", "number3.json",
                                "number4.json", "string.json", "string2.json", "string3.json", "string4.json",
                                "types.json", "comment.json", "comment2.json" };
        for (const char* name : names)
        {
            std::ifstream file (std::string (argv[2]) + "/" + name, std::ios::binary);
            std::ostringstream text;
            text << file.rdbuf ();
            if (!text.str ().empty ())
            {
                seeds.push_back (text.str ().substr (0, 4096));
            }
        }
    }

    for (long i = 0; i < iterations; ++i)
    {
        std::string input = seeds[nextRandom (seeds.size ())];
        if (i % 8 != 0)
        {
            mutate (input, seeds);
        }
        // The first byte selects the check.
        const unsigned char kind = static_cast<unsigned char> (nextRandom ());
        if ((kind >> 5) == 4)
        {
            const std::uint64_t bits = nextRandom ();
            input.assign (reinterpret_cast<const char*> (&bits), sizeof (bits));
        }
        input.insert (input.begin (), static_cast<char> (kind));
        checkInput (reinterpret_cast<const std::uint8_t*> (input.data ()), input.size ());
    }
    std::cout << iterations << " inputs passed." << std::endl;
    return 0;
}

#endif
