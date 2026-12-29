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
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <random>
#include <sstream>
#include <streambuf>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <cookjson.h>

#include "test_allocator.h"
#include "unittest.h"

using cookjson::JsonError;
using cookjson::JsonException;
using cookjson::JsonValue;
using cookjson::JsonWriter;
using cookjson::parseJson;
using cookjson::StringOutput;
using cookjson::toJson;
using cookjson::Utf16JsonValue;
using cookjson::Utf16StringOutput;

typedef JsonWriter<StringOutput>    Writer;

// Whether write () accepts a type
template<class T>
static auto
canWrite (int) -> decltype (std::declval<Writer&> ().write (std::declval<T> ()), std::true_type ());
template<class T>
static std::false_type canWrite (...);

static_assert (decltype (canWrite<unsigned char> (0))::value, "integers must be accepted");
static_assert (decltype (canWrite<std::string> (0))::value, "strings must be accepted");
static_assert (!decltype (canWrite<int*> (0))::value, "pointers must not convert");
static_assert (!decltype (canWrite<char> (0))::value, "characters must not convert");
static_assert (!decltype (canWrite<char16_t> (0))::value, "characters must not convert");

// Whether all functions with a key accept a type
template<class T>
static auto
canBeKey (int) -> decltype (std::declval<Writer&> ().writeKey (std::declval<T> ()),
                            std::declval<Writer&> ().startObject (std::declval<T> ()),
                            std::declval<Writer&> ().startArray (std::declval<T> ()),
                            std::declval<Writer&> ().write (std::declval<T> (), 1), std::true_type ());
template<class T>
static std::false_type canBeKey (...);

static_assert (decltype (canBeKey<const char*> (0))::value, "C strings must be accepted");
static_assert (decltype (canBeKey<char*> (0))::value, "C strings must be accepted");
static_assert (decltype (canBeKey<std::string> (0))::value, "strings must be accepted");
static_assert (decltype (canBeKey<cookjson::StringRef> (0))::value, "strings must be accepted");
static_assert (!decltype (canBeKey<const char16_t*> (0))::value, "the encoding must be the same");

// Whether each function rejects nullptr as a key
#define REJECTS_NULL(NAME, CALL) \
    template<class T> static auto NAME (int) -> decltype (std::declval<Writer&> ().CALL, std::true_type ()); \
    template<class T> static std::false_type NAME (...); \
    static_assert (!decltype (NAME<std::nullptr_t> (0))::value, "a key cannot be null")
REJECTS_NULL (nullKey, writeKey (std::declval<T> ()));
REJECTS_NULL (nullObject, startObject (std::declval<T> ()));
REJECTS_NULL (nullArray, startArray (std::declval<T> ()));
REJECTS_NULL (nullMember, write (std::declval<T> (), 1));
REJECTS_NULL (nullRaw, writeRaw (std::declval<T> ()));
REJECTS_NULL (nullRawKey, writeRaw (std::declval<T> (), "1"));
REJECTS_NULL (nullRawValue, writeRaw ("a", std::declval<T> ()));

static std::u16string
toUtf16 (const std::string& ascii)
{
    return std::u16string (ascii.begin (), ascii.end ());
}

// Run a function that has to fail, and get the error.
template<class Function>
static JsonError
getError (Function function)
{
    try
    {
        function ();
    }
    catch (const JsonException& ex)
    {
        return ex.getError ();
    }
    std::cerr << "There was no exception." << std::endl;
    std::exit (1);
}

// Write one value.
template<class T>
static std::string
writeOne (const T& value)
{
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    writer.write (value);
    writer.finish ();
    return json;
}

static void
testValues ()
{
    ASSERT_EQ (writeOne (nullptr), "null");
    ASSERT_EQ (writeOne (true), "true");
    ASSERT_EQ (writeOne (false), "false");
    ASSERT_EQ (writeOne ("a"), "\"a\"");
    ASSERT_EQ (writeOne (std::string ("b")), "\"b\"");
    ASSERT_EQ (writeOne (cookjson::StringRef ("cd", 1)), "\"c\"");
    ASSERT_EQ (writeOne (JsonValue (1)), "1");

    ASSERT_EQ (writeOne (0), "0");
    ASSERT_EQ (writeOne (static_cast<signed char> (-5)), "-5");
    ASSERT_EQ (writeOne (static_cast<unsigned char> (200)), "200");
    // all numbers of digits
    std::string digits;
    std::uint64_t number = 0;
    for (int i = 1; i < 20; ++i)
    {
        digits += static_cast<char> ('0' + i % 10);
        number = number * 10 + static_cast<std::uint64_t> (i % 10);
        ASSERT_EQ (writeOne (number), digits);
        ASSERT_EQ (writeOne (std::stoull ("1" + std::string (digits.size () - 1, '0'))),
                   "1" + std::string (digits.size () - 1, '0'));
        ASSERT_EQ (writeOne (std::stoull (std::string (digits.size (), '9'))), std::string (digits.size (), '9'));
    }
    ASSERT_EQ (writeOne (INT64_MIN), "-9223372036854775808");
    ASSERT_EQ (writeOne (INT64_MAX), "9223372036854775807");
    ASSERT_EQ (writeOne (UINT64_MAX), "18446744073709551615");
}

static void
testDoubles ()
{
    const std::pair<double, const char*> numbers[] =
    {
        { 0.0, "0.0" }, { -0.0, "-0.0" }, { 1, "1.0" }, { -2.5, "-2.5" }, { 0.1, "0.1" }, { 100, "100.0" },
        { 0.1 + 0.2, "0.30000000000000004" }, { 1.0 / 3, "0.3333333333333333" }, { 12.5, "12.5" },
        { 0.0001, "0.0001" }, { 0.00001, "1e-5" }, { 0.000012345, "1.2345e-5" },
        { 1234567890123456, "1234567890123456.0" }, { 1e15, "1000000000000000.0" }, { 1e16, "1e16" },
        { 9007199254740991, "9007199254740991.0" }, { 9007199254740993, "9007199254740992.0" },
        { 1e23, "1e23" }, { 9.5367431640625e-7, "9.5367431640625e-7" }, { 5e-324, "5e-324" },
        { 2.2250738585072014e-308, "2.2250738585072014e-308" }, { 2.225073858507201e-308, "2.225073858507201e-308" },
        { -1.7976931348623157e308, "-1.7976931348623157e308" },
        // the last exponents with powers from the table, and the next ones
        { 1e64, "1e64" }, { 1e80, "1e80" }, { 1e81, "1e81" }, { 1e-48, "1e-48" }, { 1e-50, "1e-50" }
    };
    for (const auto& number : numbers)
    {
        ASSERT_EQ (writeOne (number.first), number.second);
    }
    ASSERT_EQ (writeOne (0.5f), "0.5");

    const auto testBits = [] (std::uint64_t bits)
    {
        double value;
        std::memcpy (&value, &bits, sizeof (value));
        if (std::isfinite (value))
        {
            const std::string json = writeOne (value);
            const double read = parseJson (json).getDouble ();
            ASSERT_TRUE (std::memcmp (&read, &value, sizeof (value)) == 0);
            ASSERT_TRUE (json.size () <= cookjson::NumberFormatter::MAX_SIZE);
        }
    };
    // The numbers around all powers of 2, and random ones
    for (std::uint64_t exponent = 0; exponent < 2047; ++exponent)
    {
        for (std::uint64_t fraction = 0; fraction < 3; ++fraction)
        {
            testBits ((exponent << 52) + fraction);
            testBits (((exponent + 1) << 52) - fraction - 1);
        }
    }
    std::mt19937_64 random (1);
    for (int i = 0; i < 20000; ++i)
    {
        testBits (random ());
    }

    const double infinity = std::numeric_limits<double>::infinity ();
    ASSERT_TRUE (getError ([=] { writeOne (infinity); }) == JsonError::RANGE);
    ASSERT_TRUE (getError ([=] { writeOne (-infinity); }) == JsonError::RANGE);
    ASSERT_TRUE (getError ([] { writeOne (std::numeric_limits<double>::quiet_NaN ()); }) == JsonError::RANGE);
    ASSERT_TRUE (getError ([] { toJson (parseJson ("1e999")); }) == JsonError::RANGE);
    ASSERT_TRUE (getError ([] { toJson (parseJson (std::string (400, '9'))); }) == JsonError::RANGE);
}

static void
testStrings ()
{
    ASSERT_EQ (writeOne (""), "\"\"");
    ASSERT_EQ (writeOne ("\" \\ /"), "\"\\\" \\\\ /\"");
    ASSERT_EQ (writeOne ("\b\t\n\f\r"), "\"\\b\\t\\n\\f\\r\"");
    ASSERT_EQ (writeOne (std::string ("\0\x01\x0b\x0e\x1f\x7f", 6)), "\"\\u0000\\u0001\\u000b\\u000e\\u001f\x7f\"");
    ASSERT_EQ (writeOne ("caf\xc3\xa9 \xf0\x9f\x98\x80"), "\"caf\xc3\xa9 \xf0\x9f\x98\x80\"");
    // each special character right after an escape
    ASSERT_EQ (writeOne ("\n\"\n\\\n\x01"), "\"\\n\\\"\\n\\\\\\n\\u0001\"");

    // around the size of the buffer, with an escape at the end
    for (std::size_t size : { 1u, 7u, 8u, 9u, 1008u, 1021u, 1022u, 1023u, 1024u, 1025u, 10000u })
    {
        const std::string text (size, 'x');
        ASSERT_EQ (writeOne (text), "\"" + text + "\"");
        ASSERT_EQ (writeOne (text + "\n"), "\"" + text + "\\n\"");
        JsonValue array = JsonValue::createArray ();
        array.getArray ().push_back (text);
        array.getArray ().push_back (12345);
        array.getArray ().push_back (nullptr);
        ASSERT_EQ (toJson (array), "[\"" + text + "\",12345,null]");
    }

    std::u16string json;
    Utf16StringOutput output (json);
    JsonWriter<Utf16StringOutput> writer (output);
    writer.startArray ();
    writer.write (u"\u00e9\n\U0001f600");
    writer.write (u"\n\"\n\\\n\x01");
    writer.write (std::u16string (5000, u'\u4e2d'));
    writer.write (-1.5);
    writer.write (true);
    writer.endArray ();
    writer.finish ();
    ASSERT_TRUE (json == u"[\"\u00e9\\n\U0001f600\",\"\\n\\\"\\n\\\\\\n\\u0001\",\"" + std::u16string (5000, u'\u4e2d') +
                         u"\",-1.5,true]");
}

// A string of each length up to more than what is copied at once, with a special
// character at each position.
template<class Output, class Char>
static void
testEscapePositions ()
{
    for (std::size_t size = 0; size <= 80; ++size)
    {
        for (std::size_t position = 0; position <= size; ++position)
        {
            // The characters have exactly this size, so that sanitizers find reads behind the end.
            std::vector<Char> text (size);
            std::basic_string<Char> expected (1, '"');
            for (std::size_t i = 0; i < size; ++i)
            {
                // 0x7f, 0x80 and more are not special, also if they are next to a special one.
                text[i] = static_cast<Char> (i == position ? "\"\\\n"[(size + i) % 3] : static_cast<int> (0x7f + i % 4));
                if (i == position)
                {
                    expected += '\\';
                }
                expected += i == position && text[i] == '\n' ? static_cast<Char> ('n') : text[i];
            }
            expected += '"';

            // Start at different positions of the buffer.
            std::basic_string<Char> json;
            Output output (json);
            JsonWriter<Output> writer (output);
            writer.startArray ();
            const std::vector<Char> before (930 + (size * 7 + position) % 95, 'x');
            writer.write ({ before.data (), before.size () });
            writer.write ({ text.data (), size });
            writer.endArray ();
            writer.finish ();
            ASSERT_TRUE (json.substr (before.size () + 4) == expected + static_cast<Char> (']'));
        }
    }
}

static void
testStructures ()
{
    const auto write = [] (unsigned int indent)
    {
        std::string json = "> ";        // is kept
        StringOutput output (json);
        Writer writer (output, indent);
        writer.startObject ();
        writer.write ("name", "lamp");
        writer.startArray ("cm");
        writer.write (10);
        writer.write (2.5);
        writer.endArray ();
        writer.startObject ("maker");
        writer.write (std::string ("city"), nullptr);
        writer.endObject ();
        writer.startArray ("empty");
        writer.startArray ();
        writer.endArray ();
        writer.startObject ();
        writer.endObject ();
        writer.endArray ();
        writer.writeKey ("last");
        writer.write (false);
        writer.endObject ();
        writer.finish ();
        return json;
    };
    ASSERT_EQ (write (0), "> {\"name\":\"lamp\",\"cm\":[10,2.5],\"maker\":{\"city\":null},\"empty\":[[],{}],"
                          "\"last\":false}");
    ASSERT_EQ (write (2), "> {\n  \"name\": \"lamp\",\n  \"cm\": [\n    10,\n    2.5\n  ],\n"
                          "  \"maker\": {\n    \"city\": null\n  },\n"
                          "  \"empty\": [\n    [],\n    {}\n  ],\n  \"last\": false\n}");

    // Arrays in one line
    {
        std::string json;
        StringOutput output (json);
        Writer writer (output, 2);
        ASSERT_TRUE (!writer.isSingleLineArrays ());
        writer.setSingleLineArrays (true);
        ASSERT_TRUE (writer.isSingleLineArrays ());
        writer.startObject ();
        writer.startArray ("cm");
        writer.write (10);
        writer.startArray ();
        writer.write (2.5);
        writer.write ("x");
        writer.endArray ();
        writer.startArray ();
        writer.endArray ();
        writer.startObject ();
        writer.write ("a", 1);
        writer.endObject ();
        writer.writeRaw ("[1,2]");
        writer.endArray ();
        writer.setSingleLineArrays (false);
        writer.startArray ("tags");         // not in one line
        writer.write (true);
        writer.endArray ();
        writer.setSingleLineArrays (true);
        writer.startArray ("empty");
        writer.endArray ();
        writer.endObject ();
        writer.finish ();
        ASSERT_EQ (json, "{\n  \"cm\": [10, [2.5, \"x\"], [], {\n      \"a\": 1\n    }, [1,2]],\n"
                         "  \"tags\": [\n    true\n  ],\n  \"empty\": []\n}");

        // An array in one line keeps its setting, and an array in it its own.
        json.clear ();
        Writer next (output, 2);
        next.setSingleLineArrays (true);
        next.startArray ();
        next.setSingleLineArrays (false);
        next.startArray ();
        next.write (1);
        next.endArray ();
        next.write (2);
        next.endArray ();
        next.finish ();
        ASSERT_EQ (json, "[[\n    1\n  ], 2]");

        // Without indentation, nothing changes.
        json.clear ();
        Writer compact (output);
        compact.setSingleLineArrays (true);
        compact.write (parseJson ("{\"a\":[1,{\"b\":2}]}"));
        compact.finish ();
        ASSERT_EQ (json, "{\"a\":[1,{\"b\":2}]}");
    }

    // The indentation is larger than the buffer.
    const std::string spaces (5000, ' ');
    ASSERT_EQ (toJson (parseJson ("[[1]]"), 5000), "[\n" + spaces + "[\n" + spaces + spaces + "1\n" + spaces + "]\n]");
}

// Everything works with pointers to characters, without any string class.
template<class Output, class Char>
static std::basic_string<Char>
writePointers (const Char* key, const Char* value)
{
    Char buffer[8] = {};
    buffer[0] = value[0];
    Char* const pointer = buffer;

    std::basic_string<Char> json;
    Output output (json);
    JsonWriter<Output> writer (output);
    writer.startObject ();
    writer.writeKey (key);
    writer.write (value);
    writer.write (key, value);
    writer.write (pointer, pointer);
    writer.write (buffer, buffer);
    writer.write (key, nullptr);
    writer.startArray (key);
    writer.write (pointer);
    writer.write ({ value, 2 });        // not NUL terminated
    writer.endArray ();
    writer.startObject (pointer);
    writer.write ({ key, 1 }, 5);
    writer.endObject ();
    writer.endObject ();
    writer.finish ();
    return json;
}

static void
testPointers ()
{
    const std::string expected = "{\"key\":\"value\",\"key\":\"value\",\"v\":\"v\",\"v\":\"v\",\"key\":null,"
                                 "\"key\":[\"v\",\"va\"],\"v\":{\"k\":5}}";
    ASSERT_EQ ((writePointers<StringOutput> ("key", "value")), expected);
    ASSERT_TRUE (writePointers<Utf16StringOutput> (u"key", u"value") == toUtf16 (expected));
}

// Call functions, given as characters, until one fails.
static int
callAll (const char* calls, JsonError& error)
{
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    int count = 0;
    try
    {
        for (; calls[count] != '\0'; ++count)
        {
            switch (calls[count])
            {
                case '{':   writer.startObject ();  break;
                case '}':   writer.endObject ();    break;
                case '[':   writer.startArray ();   break;
                case ']':   writer.endArray ();     break;
                case 'k':   writer.writeKey ("k");  break;
                case '1':   writer.write (1);       break;
                default:    writer.finish ();       break;
            }
        }
    }
    catch (const JsonException& ex)
    {
        error = ex.getError ();
        return count;
    }
    return -1;
}

static void
testWrongCalls ()
{
    // The last call of each has to fail.
    for (const char* calls : { "}", "]", "k", ".", "11", "1{", "1k", "1}", "{1", "{{", "{[", "{]", "{.", "{kk", "{k}",
                               "{k.", "{k1]", "{k11", "[k", "[}", "[.", "[1}", "[1k", "[].[", "{}}", "[{]", "{k[}" })
    {
        JsonError error = JsonError::SYNTAX;
        ASSERT_EQ (callAll (calls, error), static_cast<int> (std::strlen (calls)) - 1);
        ASSERT_TRUE (error == JsonError::STATE);
    }
    JsonError error;
    ASSERT_EQ (callAll ("{k[1{}[]]k1}..", error), -1);

    // A number that cannot be written changes nothing, so that another can be.
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    writer.startArray ();
    ASSERT_TRUE (getError ([&] { writer.write (std::nan ("")); }) == JsonError::RANGE);
    writer.write (nullptr);
    writer.endArray ();
    writer.finish ();
    ASSERT_EQ (json, "[null]");
}

static void
testAllocator ()
{
    Heap heap = { 0, 0, 100000 };
    {
        typedef JsonWriter<StringOutput, TestAllocator<int> > CustomWriter;     // has to be rebound
        std::string json;
        StringOutput output (json);
        CustomWriter writer (output, 0, false, TestAllocator<int> (heap));
        for (int i = 0; i < 100; ++i)
        {
            writer.startArray ();
        }
        ASSERT_TRUE (heap.count > 0);
        for (int i = 0; i < 100; ++i)
        {
            writer.endArray ();
        }
        writer.finish ();
        ASSERT_EQ (json, std::string (100, '[') + std::string (100, ']'));

        // Not enough memory
        heap.limit = heap.bytes;
        CustomWriter failed (output, 0, false, TestAllocator<int> (heap));
        bool thrown = false;
        try
        {
            failed.startArray ();
        }
        catch (const std::bad_alloc&)
        {
            thrown = true;
        }
        ASSERT_TRUE (thrown);
        // It must not finish as if the value was there.
        ASSERT_TRUE (getError ([&] { failed.write (1); }) == JsonError::STATE);
        ASSERT_TRUE (getError ([&] { failed.finish (); }) == JsonError::STATE);
    }
    ASSERT_EQ (heap.count, 0u);
}

static void
testRaw ()
{
    const std::string large = "[" + std::string (5000, ' ') + "]";
    std::string json;
    StringOutput output (json);
    Writer writer (output, 1);
    writer.startObject ();
    writer.writeKey ("a");
    writer.writeRaw ("{\"x\": [1]}");
    writer.writeRaw ("b", "2");
    writer.writeRaw (std::string ("c"), cookjson::StringRef ("345", 1));
    writer.startArray ("d");
    writer.writeRaw (large);
    writer.writeRaw ("null");
    writer.endArray ();
    ASSERT_TRUE (getError ([&] { writer.writeRaw ("1"); }) == JsonError::STATE);       // needs a key
    writer.endObject ();
    ASSERT_TRUE (getError ([&] { writer.writeRaw ("1"); }) == JsonError::STATE);
    writer.finish ();
    ASSERT_EQ (json, "{\n \"a\": {\"x\": [1]},\n \"b\": 2,\n \"c\": 3,\n \"d\": [\n  " + large + ",\n  null\n ]\n}");
    parseJson (json);

    std::u16string wide;
    Utf16StringOutput wideOutput (wide);
    JsonWriter<Utf16StringOutput> wideWriter (wideOutput);
    wideWriter.writeRaw (u"[1, 2]");
    wideWriter.finish ();
    ASSERT_TRUE (wide == u"[1, 2]");
}

static void
testEncoding ()
{
    const std::string invalid = "a\xff";
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    ASSERT_TRUE (!writer.isValidateEncoding ());
    writer.startObject ();
    writer.write ("not checked", invalid);
    writer.setValidateEncoding (true);
    ASSERT_TRUE (writer.isValidateEncoding ());
    // Nothing is written, so it is possible to go on.
    ASSERT_TRUE (getError ([&] { writer.writeKey (invalid); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([&] { writer.startArray (invalid); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([&] { writer.write ("b", invalid); }) == JsonError::SYNTAX);
    writer.write ("\xc3\xa9");
    writer.writeKey ("c");
    ASSERT_TRUE (getError ([&] { writer.writeRaw ("\"\xc3\""); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([&] { writer.write (JsonValue (invalid)); }) == JsonError::SYNTAX);
    writer.writeRaw ("\"\xc3\xa9\"");
    writer.endObject ();
    writer.finish ();
    ASSERT_EQ (json, "{\"not checked\":\"a\xff\",\"b\":\"\xc3\xa9\",\"c\":\"\xc3\xa9\"}");

    std::u16string wide;
    Utf16StringOutput wideOutput (wide);
    JsonWriter<Utf16StringOutput> wideWriter (wideOutput);
    wideWriter.setValidateEncoding (true);
    ASSERT_TRUE (getError ([&] { wideWriter.write (std::u16string (1, 0xd83d)); }) == JsonError::SYNTAX);
    wideWriter.write (std::u16string { 0xd83d, 0xde00 });
    wideWriter.finish ();
    ASSERT_EQ (wide.size (), 4u);
}

static void
testNanAndInfinity ()
{
    const double infinity = std::numeric_limits<double>::infinity ();
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    ASSERT_TRUE (!writer.isWriteNanAndInfinity ());
    writer.startArray ();
    ASSERT_TRUE (getError ([&] { writer.write (infinity); }) == JsonError::RANGE);
    writer.setWriteNanAndInfinity (true);
    ASSERT_TRUE (writer.isWriteNanAndInfinity ());
    writer.write (std::numeric_limits<double>::quiet_NaN ());
    writer.write (infinity);
    writer.write (-infinity);
    writer.write (std::numeric_limits<float>::infinity ());
    writer.write (parseJson ("[1e999, -1e999]"));
    writer.write (parseJson (std::string (400, '9')));
    writer.write (1.5);
    writer.endArray ();
    writer.finish ();
    ASSERT_EQ (json, "[NaN,Infinity,-Infinity,Infinity,[Infinity,-Infinity],Infinity,1.5]");

    // The reader reads them back with its option.
    cookjson::MemorySource source (json);
    cookjson::JsonReader<cookjson::MemorySource> reader (source);
    reader.setAllowNanAndInfinity (true);
    const JsonValue value = cookjson::readValue (reader);
    ASSERT_TRUE (std::isnan (value[0].getDouble ()));
    ASSERT_EQ (value[2].getDouble (), -infinity);

    std::u16string wide;
    Utf16StringOutput wideOutput (wide);
    JsonWriter<Utf16StringOutput> wideWriter (wideOutput, 2);
    wideWriter.setWriteNanAndInfinity (true);
    wideWriter.startObject ();
    wideWriter.write (u"a", -infinity);
    wideWriter.endObject ();
    wideWriter.finish ();
    ASSERT_TRUE (wide == u"{\n  \"a\": -Infinity\n}");
}

// Write a double with a number of decimal places.
static std::string
writeRounded (double value, int places)
{
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    writer.setMaxDecimalPlaces (places);
    writer.write (value);
    writer.finish ();

    std::u16string wide;
    Utf16StringOutput wideOutput (wide);
    JsonWriter<Utf16StringOutput> wideWriter (wideOutput);
    wideWriter.setMaxDecimalPlaces (places);
    wideWriter.write (value);
    wideWriter.finish ();
    ASSERT_TRUE (wide == toUtf16 (json));
    return json;
}

// What printf () writes, with the zeros at the end removed.
static std::string
printRounded (double value, int places)
{
    char text[400];
    std::snprintf (text, sizeof (text), "%.*f", places, value);
    std::string result (text);
    std::replace (result.begin (), result.end (), ',', '.');    // for other locales
    if (result.find ('.') == std::string::npos)
    {
        result += ".0";
    }
    while (result.back () == '0' && result[result.size () - 2] != '.')
    {
        result.pop_back ();
    }
    return result;
}

static void
testDecimalPlaces ()
{
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    ASSERT_EQ (writer.getMaxDecimalPlaces (), -1);
    writer.setMaxDecimalPlaces (3);
    ASSERT_EQ (writer.getMaxDecimalPlaces (), 3);
    writer.setMaxDecimalPlaces (-5);
    ASSERT_EQ (writer.getMaxDecimalPlaces (), -1);

    ASSERT_EQ (writeRounded (0.3333333333333333, 2), "0.33");
    ASSERT_EQ (writeRounded (2.0 / 3, 2), "0.67");
    ASSERT_EQ (writeRounded (-2.0 / 3, 3), "-0.667");
    ASSERT_EQ (writeRounded (0.1, 1), "0.1");
    ASSERT_EQ (writeRounded (0.1, 0), "0.0");
    ASSERT_EQ (writeRounded (0.6, 0), "1.0");
    ASSERT_EQ (writeRounded (-0.6, 0), "-1.0");
    ASSERT_EQ (writeRounded (-0.001, 2), "-0.0");
    ASSERT_EQ (writeRounded (0.0, 2), "0.0");
    ASSERT_EQ (writeRounded (-0.0, 2), "-0.0");
    ASSERT_EQ (writeRounded (123.0, 0), "123.0");
    ASSERT_EQ (writeRounded (1e300, 2), "1e300");
    ASSERT_EQ (writeRounded (123456.789, 1), "123456.8");
    ASSERT_EQ (writeRounded (9.996, 2), "10.0");
    ASSERT_EQ (writeRounded (99.96, 1), "100.0");
    // Ties between 2^51 and 2^52, where the last bit is 1/2, go to even.
    ASSERT_EQ (writeRounded (2251799813685248.5, 0), "2251799813685248.0");
    ASSERT_EQ (writeRounded (2251799813685249.5, 0), "2251799813685250.0");

    // Places that do not fit in an int keep the shortest digits.
    {
        char text[cookjson::NumberFormatter::MAX_SIZE];
        char* end = cookjson::NumberFormatter::format (15.0, 4294967295u, text);
        ASSERT_EQ (std::string (text, end), "15.0");
        end = cookjson::NumberFormatter::format (5e-324, 0x80000000u, text);
        ASSERT_EQ (std::string (text, end), "5e-324");
        end = cookjson::NumberFormatter::format (123.456, 4294967295u, text);
        ASSERT_EQ (std::string (text, end), "123.456");
    }
    ASSERT_EQ (writeRounded (0.195, 2), "0.2");      // 0.19500000000000000666
    ASSERT_EQ (writeRounded (1.25e-10, 11), "1.3e-10");  // 1.25000000000000007785e-10
    ASSERT_EQ (writeRounded (1.35e-10, 11), "1.3e-10");  // 1.34999999999999999102e-10
    ASSERT_EQ (writeRounded (1.25e-10, 9), "0.0");
    ASSERT_EQ (writeRounded (5e-324, 400), "5e-324");
    ASSERT_EQ (writeRounded (5e-324, 323), "0.0");
    ASSERT_EQ (writeRounded (5e-324, 324), "5e-324");
    ASSERT_EQ (writeRounded (1.5, 1000), "1.5");

    // Halfway cases go to even digits if they are exact, and the shortest
    // digits do not tell if they are not.
    ASSERT_EQ (writeRounded (0.5, 0), "0.0");
    ASSERT_EQ (writeRounded (1.5, 0), "2.0");
    ASSERT_EQ (writeRounded (2.5, 0), "2.0");
    ASSERT_EQ (writeRounded (0.125, 2), "0.12");
    ASSERT_EQ (writeRounded (0.375, 2), "0.38");
    ASSERT_EQ (writeRounded (1.005, 2), "1.0");      // 1.00499999999999989342
    ASSERT_EQ (writeRounded (1.015, 2), "1.01");     // 1.01499999999999990230
    ASSERT_EQ (writeRounded (1.025, 2), "1.02");     // 1.02499999999999991118
    ASSERT_EQ (writeRounded (1.035, 2), "1.03");     // 1.03499999999999992006
    ASSERT_EQ (writeRounded (1.045, 2), "1.04");     // 1.04499999999999992895
    ASSERT_EQ (writeRounded (2.675, 2), "2.67");     // 2.67499999999999982236
    ASSERT_EQ (writeRounded (0.045, 2), "0.04");     // 0.04499999999999999833
    ASSERT_EQ (writeRounded (1.115, 2), "1.11");     // 1.11499999999999999112
    ASSERT_EQ (writeRounded (5e-5, 4), "0.0001");    // 0.00005000000000000000240

    // Against printf () with many numbers, also halfway cases.  The places
    // that fit are tested many times.
    std::uint64_t seed = 12345;
    const auto random = [&seed] ()
    {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        return seed >> 11;
    };
    for (int i = 0; i < 200000; ++i)
    {
        const int places = static_cast<int> (random () % 12);
        double value;
        switch (i % 4)
        {
            case 0:     // any digits
                value = static_cast<double> (random () % 100000000000ull) / std::pow (10.0, static_cast<double> (random () % 14));
                break;
            case 1:     // halfway cases with the shortest digits
                value = (static_cast<double> (random () % 1000000) * 10 + 5) / std::pow (10.0, places + 1);
                break;
            case 2:     // exact halfway cases
                value = static_cast<double> (random () % 1000000) / static_cast<double> (1u << (random () % 20));
                break;
            default:    // all bits
            {
                const std::uint64_t bits = (random () & ((static_cast<std::uint64_t> (1) << 52) - 1)) |
                                           (static_cast<std::uint64_t> (1013 + random () % 60) << 52);
                std::memcpy (&value, &bits, sizeof (value));
                break;
            }
        }
        if (i % 3 == 0)
        {
            value = -value;
        }
        if (std::fabs (value) < 1e-3 || std::fabs (value) >= 1e15)
        {
            continue;       // written with an exponent
        }
        // The shortest digits are kept if they have few enough places, and
        // printf () writes the exact value.
        const std::string shortest = writeOne (value);
        const std::size_t point = shortest.find ('.');
        const bool fits = point != std::string::npos && shortest.find ('e') == std::string::npos &&
                          shortest.size () - point - 1 <= static_cast<std::size_t> (places);
        const std::string written = writeRounded (value, places);
        const std::string printed = fits ? shortest : printRounded (value, places);
        if (written != printed)
        {
            std::cerr << written << " " << printed << " places " << places << std::endl;
        }
        ASSERT_EQ (written, printed);
    }
}

static void
testEscapeNonAscii ()
{
    std::string json;
    StringOutput output (json);
    Writer writer (output);
    ASSERT_TRUE (!writer.isEscapeNonAscii ());
    writer.setEscapeNonAscii (true);
    ASSERT_TRUE (writer.isEscapeNonAscii ());
    writer.startObject ();
    writer.write ("caf\xc3\xa9", "\xe4\xb8\xad \xf0\x9f\x98\x80\n\"\\\x01/\x7f");
    // Nothing is written, so it is possible to go on.
    ASSERT_TRUE (getError ([&] { writer.writeKey ("a\xff"); }) == JsonError::SYNTAX);
    writer.writeKey ("b");
    ASSERT_TRUE (getError ([&] { writer.write ("\xc3"); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([&] { writer.write (JsonValue ("\xed\xa0\x80")); }) == JsonError::SYNTAX);
    writer.write (1);
    writer.writeRaw ("c", "\"\xc3\xa9\"");
    writer.write ("d", std::string (3000, 'x') + "\xc3\xa9");
    writer.endObject ();
    writer.finish ();
    ASSERT_EQ (json, "{\"caf\\u00e9\":\"\\u4e2d \\ud83d\\ude00\\n\\\"\\\\\\u0001/\x7f\",\"b\":1,\"c\":\"\xc3\xa9\","
                     "\"d\":\"" + std::string (3000, 'x') + "\\u00e9\"}");
    // The escapes are read as the same text.
    const JsonValue value = parseJson (json);
    ASSERT_EQ (value["caf\xc3\xa9"].getString (), "\xe4\xb8\xad \xf0\x9f\x98\x80\n\"\\\x01/\x7f");
    for (const char ch : json)
    {
        ASSERT_TRUE (static_cast<unsigned char> (ch) < 0x80 || json.find ("\"c\"") < json.find (ch));
    }

    std::u16string wide;
    Utf16StringOutput wideOutput (wide);
    JsonWriter<Utf16StringOutput> wideWriter (wideOutput);
    wideWriter.setEscapeNonAscii (true);
    wideWriter.startArray ();
    ASSERT_TRUE (getError ([&] { wideWriter.write (std::u16string (1, 0xd83d)); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([&] { wideWriter.write (std::u16string (1, 0xde00)); }) == JsonError::SYNTAX);
    wideWriter.write (std::u16string { 0xe9, 0x4e2d, 0xd83d, 0xde00, 'a', 0xffff });
    wideWriter.endArray ();
    wideWriter.finish ();
    ASSERT_TRUE (wide == u"[\"\\u00e9\\u4e2d\\ud83d\\ude00a\\uffff\"]");
}

static void
testBOM ()
{
    std::string json;
    StringOutput output (json);
    Writer writer (output, 2, true);
    writer.startArray ();
    writer.write (1);
    writer.endArray ();
    writer.finish ();
    ASSERT_EQ (json, "\xef\xbb\xbf[\n  1\n]");
    ASSERT_EQ (toJson (parseJson (json)), "[1]");

    std::u16string json16;
    Utf16StringOutput output16 (json16);
    JsonWriter<Utf16StringOutput> writer16 (output16, 0, true);
    writer16.write (u"a");
    writer16.finish ();
    ASSERT_TRUE (json16 == u"\ufeff\"a\"");
    ASSERT_TRUE (toJson (parseJson (json16)) == u"\"a\"");

    // A file that starts with a byte order mark can be read again.
    std::stringstream stream;
    cookjson::Utf16StreamOutput streamOutput (stream);
    JsonWriter<cookjson::Utf16StreamOutput> streamWriter (streamOutput, 0, true);
    streamWriter.write (u"\u4e2d");
    streamWriter.finish ();
    ASSERT_EQ (stream.str ().size (), 8u);
    cookjson::Utf16StreamSource<> source (stream);
    cookjson::JsonReader<cookjson::Utf16StreamSource<> > reader (source);
    ASSERT_TRUE (toJson (cookjson::readValue (reader)) == u"\"\u4e2d\"");
}

static void
testDom ()
{
    for (const std::string json : { "null", "[]", "{}", "-0", "-0.0", "0", "2.0", "18446744073709551615",
                                    "[true,false,1,-1,0.5,\"\\u0001\",{\"a\":{\"b\":[]},\"a\":1}]",
                                    "18446744073709552000", "-9223372036854775809000",
                                    "{\"\":\"a long string that is not in the value\"}" })
    {
        const std::string expected = json == "-9223372036854775809000" ? "-9223372036854776000000" : json;
        ASSERT_EQ (toJson (parseJson (json)), expected);
        ASSERT_TRUE (toJson (parseJson (toUtf16 (json))) == toUtf16 (expected));
    }
    // the largest integer
    const std::string digits = toJson (parseJson ("17976931348623157" + std::string (292, '0')));
    ASSERT_EQ (digits, "17976931348623157" + std::string (292, '0'));

    // This is deeper than readValue () allows by default.
    JsonValue deep;
    for (int i = 0; i < 2000; ++i)
    {
        JsonValue outer = JsonValue::createArray ();
        outer.getArray ().push_back (std::move (deep));
        deep = std::move (outer);
    }
    ASSERT_EQ (toJson (deep), std::string (2000, '[') + "null" + std::string (2000, ']'));
}

// An output that accepts only some characters.
struct LimitedOutput
{
    typedef char    char_type;

    void
    write (const char*, std::size_t size)
    {
        if (size > left)
        {
            throw JsonException (JsonError::IO, "full");
        }
        left -= size;
    }

    std::size_t left;
};

// The buffer of a stream that accepts nothing.
struct FullBuffer : std::streambuf
{
};

// The buffer of a stream that cannot be flushed.
struct UnflushedBuffer : std::streambuf
{
    int sync () override { return -1; }
};

// The buffer of a stream that throws something that is not a std::exception.
struct NumberBuffer : std::streambuf
{
    int_type overflow (int_type) override { throw 5; }
};

template<class Output, class File>
static void
writeFile (File& file, const std::basic_string<typename Output::char_type>& text)
{
    Output output (file);
    JsonWriter<Output> writer (output);
    writer.startArray ();
    writer.write (text);
    writer.write (1);
    writer.endArray ();
    writer.finish ();
}

static void
testOutputs ()
{
    const std::string text (6000, 'x');
    const std::string expected = "[\"" + text + "\",1]";
    const std::u16string text16 (6000, u'\u4e2d');
    const std::u16string expected16 = u"[\"" + text16 + u"\",1]";
    {
        std::ostringstream stream;
        writeFile<cookjson::StreamOutput> (stream, text);
        ASSERT_EQ (stream.str (), expected);
        stream.setstate (std::ios::badbit);
        ASSERT_TRUE (getError ([&] { writeFile<cookjson::StreamOutput> (stream, text); }) == JsonError::IO);
    }
    {
        std::stringstream stream;
        writeFile<cookjson::Utf16StreamOutput> (stream, text16);
        cookjson::Utf16StreamSource<> source (stream);
        cookjson::JsonReader<cookjson::Utf16StreamSource<> > reader (source);
        ASSERT_TRUE (toJson (cookjson::readValue (reader)) == expected16);
    }

    const char* const name = "test_writer.tmp";
    std::FILE* file = std::fopen (name, "wb");
    ASSERT_TRUE (file != nullptr);
    writeFile<cookjson::FileOutput> (file, text);
    ASSERT_EQ (std::fclose (file), 0);
    file = std::fopen (name, "rb");
    ASSERT_TRUE (file != nullptr);
    {
        cookjson::FileSource<> source (file);
        cookjson::JsonReader<cookjson::FileSource<> > reader (source);
        ASSERT_EQ (toJson (cookjson::readValue (reader)), expected);
    }
    // The file is not open for writing.
    ASSERT_TRUE (getError ([&] { writeFile<cookjson::FileOutput> (file, std::string (100000, 'x')); }) ==
                 JsonError::IO);
    std::fclose (file);

    file = std::fopen (name, "wb");
    ASSERT_TRUE (file != nullptr);
    writeFile<cookjson::Utf16FileOutput> (file, text16);
    ASSERT_EQ (std::fclose (file), 0);
    file = std::fopen (name, "rb");
    ASSERT_TRUE (file != nullptr);
    {
        cookjson::Utf16FileSource<> source (file);
        cookjson::JsonReader<cookjson::Utf16FileSource<> > reader (source);
        ASSERT_TRUE (toJson (cookjson::readValue (reader)) == expected16);
    }
    std::fclose (file);
    std::remove (name);

    // An error of the output comes through, at any position.
    for (std::size_t size = 0; size < expected.size (); size += 1000)
    {
        LimitedOutput output = { size };
        JsonWriter<LimitedOutput> writer (output);
        ASSERT_TRUE (getError ([&]
        {
            writer.write (parseJson (expected));
            writer.finish ();
        }) == JsonError::IO);
        // The rest is lost, so it must not look complete later.
        output.left = 1000000;
        ASSERT_TRUE (getError ([&] { writer.finish (); }) == JsonError::STATE);
        ASSERT_TRUE (getError ([&] { writer.write (1); }) == JsonError::STATE);
        ASSERT_TRUE (getError ([&] { writer.endArray (); }) == JsonError::STATE);
    }
    // The same for a string that is given to the output without a copy, and
    // for the last part.
    for (const std::string& value : { text, std::string ("x") })
    {
        LimitedOutput output = { 1 };
        JsonWriter<LimitedOutput> writer (output);
        ASSERT_TRUE (getError ([&]
        {
            writer.write (value);
            writer.finish ();
        }) == JsonError::IO);
        output.left = 1000000;
        ASSERT_TRUE (getError ([&] { writer.finish (); }) == JsonError::STATE);
    }

    // A stream that throws its own exceptions
    {
        FullBuffer full;
        std::ostream stream (&full);
        stream.exceptions (std::ios::failbit | std::ios::badbit);
        ASSERT_TRUE (getError ([&] { writeFile<cookjson::StreamOutput> (stream, text); }) == JsonError::IO);
    }
    // A tied stream is flushed first.  If it throws, the text is not written,
    // but the state of the stream does not change.
    {
        UnflushedBuffer unflushed;
        std::ostream tied (&unflushed);
        tied.exceptions (std::ios::failbit | std::ios::badbit);
        std::ostringstream stream;
        stream.tie (&tied);
        ASSERT_TRUE (getError ([&] { writeFile<cookjson::StreamOutput> (stream, text); }) == JsonError::IO);
    }
    {
        NumberBuffer buffer;
        std::ostream stream (&buffer);
        stream.exceptions (std::ios::badbit);
        int thrown = 0;
        try
        {
            writeFile<cookjson::StreamOutput> (stream, text);
        }
        catch (int number)
        {
            thrown = number;
        }
        ASSERT_EQ (thrown, 5);
    }
}

// Writing and reading again gives the same text.
static void
testFiles (const std::string& dir)
{
    for (const char* name : { "binary", "complex1", "complex1_pretty", "large", "long", "nested1", "nested2", "number",
                              "number2", "number3", "number4", "string", "string2", "string3", "string4", "types" })
    {
        std::ifstream stream ((dir + "/" + name + ".json").c_str (), std::ios::binary);
        cookjson::StreamSource<> source (stream);
        cookjson::JsonReader<cookjson::StreamSource<> > reader (source);
        const JsonValue value = readValue (reader);
        const std::string json = toJson (value);
        const std::string pretty = toJson (value, 4);
        ASSERT_TRUE (toJson (parseJson (json)) == json);
        ASSERT_TRUE (toJson (parseJson (pretty)) == json);
        ASSERT_TRUE (toJson (parseJson (pretty), 4) == pretty);
    }
}

int
main (int argc, const char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: " << argv[0] << " [test data directory]" << std::endl;
        return 1;
    }
    testValues ();
    testDoubles ();
    testStrings ();
    testEscapePositions<StringOutput, char> ();
    testEscapePositions<Utf16StringOutput, char16_t> ();
    testStructures ();
    testPointers ();
    testWrongCalls ();
    testAllocator ();
    testRaw ();
    testEncoding ();
    testNanAndInfinity ();
    testDecimalPlaces ();
    testEscapeNonAscii ();
    testBOM ();
    testDom ();
    testOutputs ();
    testFiles (argv[1]);
    // The decimal comma of some locales must not matter.
    for (const char* name : { "de_DE.UTF-8", "de_DE" })
    {
        if (std::setlocale (LC_ALL, name) != nullptr)
        {
            testDoubles ();
        }
    }
    std::cout << "All tests passed." << std::endl;
    return 0;
}
