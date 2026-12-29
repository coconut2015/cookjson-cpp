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
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

#include <cookjson.h>

#include "test_allocator.h"
#include "unittest.h"

using cookjson::Event;
using cookjson::JsonArray;
using cookjson::JsonError;
using cookjson::JsonException;
using cookjson::JsonObject;
using cookjson::JsonReader;
using cookjson::JsonType;
using cookjson::JsonValue;
using cookjson::MemorySource;
using cookjson::parseJson;
using cookjson::readValue;
using cookjson::StringRef;
using cookjson::Utf16JsonValue;

// Vectors only move values if this cannot throw.
static_assert (std::is_nothrow_move_constructible<JsonValue>::value, "moving must not throw");
static_assert (std::is_nothrow_move_assignable<JsonValue>::value, "moving must not throw");
// These would otherwise silently become a boolean or a number.
static_assert (!std::is_constructible<JsonValue, int*>::value, "pointers must not convert");
static_assert (!std::is_constructible<JsonValue, char>::value, "characters must not convert");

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
    std::cerr << "there was no exception" << std::endl;
    std::exit (1);
}

template<class Char>
static std::string
toText (const cookjson::BasicStringRef<Char>& text)
{
    std::string result;
    for (Char ch : text)
    {
        result += std::to_string (static_cast<unsigned int> (static_cast<typename std::make_unsigned<Char>::type> (ch)));
        result += ' ';
    }
    return result;
}

// Describe a value, to compare it with the events.
template<class Value>
static void
describe (const Value& value, std::string& out)
{
    switch (value.getType ())
    {
        case JsonType::NULL_VALUE:
            out += "null\n";
            break;
        case JsonType::BOOLEAN:
            out += value.getBool () ? "true\n" : "false\n";
            break;
        case JsonType::NUMBER:
        {
            char text[64];
            std::snprintf (text, sizeof (text), "%d %.17g\n", value.isIntegralNumber (), value.getDouble ());
            out += text;
            break;
        }
        case JsonType::STRING:
            out += toText (value.getString ()) + "\n";
            break;
        case JsonType::ARRAY:
            out += "[\n";
            for (const Value& item : value.getArray ())
            {
                describe (item, out);
            }
            out += "]\n";
            break;
        case JsonType::OBJECT:
            out += "{\n";
            for (const auto& member : value.getObject ())
            {
                out += "key " + toText (member.getKey ()) + "\n";
                describe (member.getValue (), out);
            }
            out += "}\n";
            break;
    }
}

// Describe the events of a document in the same way.
template<class Reader>
static std::string
describeEvents (Reader& reader)
{
    std::string out;
    while (reader.hasNext ())
    {
        switch (reader.next ())
        {
            case Event::START_OBJECT:   out += "{\n"; break;
            case Event::END_OBJECT:     out += "}\n"; break;
            case Event::START_ARRAY:    out += "[\n"; break;
            case Event::END_ARRAY:      out += "]\n"; break;
            case Event::KEY_NAME:       out += "key " + toText (reader.getString ()) + "\n"; break;
            case Event::VALUE_STRING:   out += toText (reader.getString ()) + "\n"; break;
            case Event::VALUE_TRUE:     out += "true\n"; break;
            case Event::VALUE_FALSE:    out += "false\n"; break;
            case Event::VALUE_NULL:     out += "null\n"; break;
            case Event::VALUE_NUMBER:
            {
                char text[64];
                std::snprintf (text, sizeof (text), "%d %.17g\n", reader.isIntegralNumber (), reader.getDouble ());
                out += text;
                break;
            }
            case Event::NONE:           break;
        }
    }
    return out;
}

static void
testTypes ()
{
    JsonValue value;
    ASSERT_TRUE (value.isNull () && value.getType () == JsonType::NULL_VALUE);
    ASSERT_TRUE (JsonValue (nullptr).isNull ());
    ASSERT_TRUE (JsonValue (true).isBool () && JsonValue (true).getBool () && !JsonValue (false).getBool ());
    ASSERT_TRUE (JsonValue (0).isNumber () && JsonValue (0.5).isNumber () && JsonValue (0.5f).isNumber ());
    ASSERT_TRUE (JsonValue ("").isString () && JsonValue (std::string ("x")).isString ());
    ASSERT_TRUE (JsonValue::createArray ().isArray () && JsonValue::createObject ().isObject ());
    ASSERT_EQ (JsonValue::createArray ().size (), 0u);
    ASSERT_EQ (JsonValue::createObject ().size (), 0u);

    const JsonValue list = parseJson ("[null, false, 1, \"x\", [], {}]");
    const char* names[] = { "null", "a boolean", "a number", "a string", "an array", "an object" };
    for (std::size_t i = 0; i < list.size (); ++i)
    {
        ASSERT_EQ (std::string (cookjson::getTypeName (list[i].getType ())), names[i]);
    }

    const JsonValue text ("x");
    ASSERT_TRUE (getError ([&] { text.getBool (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.getInt (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.getDouble (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.isIntegralNumber (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.getArray (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.getObject (); }) == JsonError::STATE);
    JsonValue changeable ("x");
    ASSERT_TRUE (getError ([&] { changeable.getArray (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { changeable.getObject (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.size (); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text[0]; }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text["x"]; }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { text.find ("x"); }) == JsonError::STATE);
    ASSERT_TRUE (getError ([&] { value.getString (); }) == JsonError::STATE);
    try
    {
        text.getInt ();
    }
    catch (const JsonException& ex)
    {
        ASSERT_EQ (std::string (ex.what ()), "getInt () cannot be called on a string");
    }
}

template<class Int>
static bool
fits (const JsonValue& value)
{
    // isInt () has to agree with getInt ().
    try
    {
        value.getInt<Int> ();
        ASSERT_TRUE (value.isInt<Int> ());
        return true;
    }
    catch (const JsonException& ex)
    {
        ASSERT_TRUE (ex.getError () == JsonError::RANGE);
        ASSERT_TRUE (!value.isInt<Int> ());
        return false;
    }
}

// All ways in which a number can fit or not fit in a type.
template<class Int>
static void
testInteger ()
{
    const Int min = (std::numeric_limits<Int>::min) ();
    const Int max = (std::numeric_limits<Int>::max) ();
    ASSERT_TRUE (fits<Int> (JsonValue (min)) && JsonValue (min).getInt<Int> () == min);
    ASSERT_TRUE (fits<Int> (JsonValue (max)) && JsonValue (max).getInt<Int> () == max);
    ASSERT_TRUE (fits<Int> (JsonValue (0)) && fits<Int> (parseJson ("-0")));
    ASSERT_EQ (fits<Int> (JsonValue (-1)), std::is_signed<Int>::value);
    ASSERT_EQ (fits<Int> (JsonValue (INT64_MIN)), std::is_signed<Int>::value && sizeof (Int) == 8);
    ASSERT_EQ (fits<Int> (JsonValue (INT64_MAX)), sizeof (Int) == 8);
    ASSERT_EQ (fits<Int> (JsonValue (UINT64_MAX)), !std::is_signed<Int>::value && sizeof (Int) == 8);
    ASSERT_TRUE (!fits<Int> (parseJson ("18446744073709551616")) && !fits<Int> (parseJson ("-9223372036854775809")));
    ASSERT_TRUE (!fits<Int> (JsonValue (1.0)));
    ASSERT_TRUE (!JsonValue ().isInt<Int> () && !JsonValue ("1").isInt<Int> ());
}

static void
testNumbers ()
{
    testInteger<signed char> ();
    testInteger<unsigned char> ();
    testInteger<short> ();
    testInteger<unsigned short> ();
    testInteger<int> ();
    testInteger<unsigned int> ();
    testInteger<long> ();
    testInteger<unsigned long> ();
    testInteger<long long> ();
    testInteger<unsigned long long> ();

    ASSERT_EQ (JsonValue (INT64_MIN).getInt (), INT64_MIN);
    ASSERT_EQ (JsonValue (INT64_MAX).getInt (), INT64_MAX);
    ASSERT_EQ (JsonValue (UINT64_MAX).getInt<std::uint64_t> (), UINT64_MAX);
    ASSERT_TRUE (!fits<std::int64_t> (JsonValue (UINT64_MAX)));
    ASSERT_TRUE (!fits<std::int64_t> (JsonValue (static_cast<std::uint64_t> (INT64_MAX) + 1)));
    ASSERT_TRUE (fits<signed char> (JsonValue (-128)) && !fits<signed char> (JsonValue (-129)));
    ASSERT_TRUE (fits<signed char> (JsonValue (127)) && !fits<signed char> (JsonValue (128)));
    ASSERT_TRUE (fits<unsigned char> (JsonValue (255)) && !fits<unsigned char> (JsonValue (256)));
    ASSERT_TRUE (!fits<unsigned char> (JsonValue (-1)) && !fits<std::uint64_t> (JsonValue (-1)));
    ASSERT_TRUE (!fits<int> (JsonValue (2.0)));
    ASSERT_TRUE (!fits<int> (JsonValue (std::numeric_limits<double>::quiet_NaN ())));

    // Integers stay exact as long as they fit.
    const char* integers[] =
    {
        "0", "1", "-1", "9223372036854775807", "-9223372036854775808", "9223372036854775808", "18446744073709551615"
    };
    for (const char* text : integers)
    {
        const JsonValue value = parseJson (text);
        ASSERT_TRUE (value.isIntegralNumber ());
        ASSERT_EQ (value.getDouble (), std::strtod (text, nullptr));
        ASSERT_EQ (text[0] == '-' ? std::to_string (value.getInt ()) : std::to_string (value.getInt<std::uint64_t> ()), text);
    }
    // These do not.
    for (const char* text : { "18446744073709551616", "-9223372036854775809", "123456789012345678901234567890" })
    {
        const JsonValue value = parseJson (text);
        ASSERT_TRUE (value.isIntegralNumber ());
        ASSERT_EQ (value.getDouble (), std::strtod (text, nullptr));
        ASSERT_TRUE (!fits<std::int64_t> (value) && !fits<std::uint64_t> (value));
    }
    const JsonValue zero = parseJson ("-0");
    ASSERT_TRUE (zero.isIntegralNumber () && std::signbit (zero.getDouble ()));
    ASSERT_EQ (zero.getInt<unsigned int> (), 0u);

    ASSERT_TRUE (fits<std::int64_t> (zero) && fits<std::uint64_t> (zero));

    ASSERT_TRUE (JsonValue (INT64_MIN).isInt () && JsonValue (INT64_MAX).isInt ());
    ASSERT_TRUE (fits<std::uint64_t> (JsonValue (UINT64_MAX)) && !fits<int> (JsonValue (UINT64_MAX)));
    ASSERT_TRUE (fits<int> (JsonValue (INT32_MIN)) && !fits<int> (JsonValue (static_cast<std::int64_t> (INT32_MIN) - 1)));

    // Other types are not integers, and this is not an error.
    const JsonValue others = parseJson ("[null, true, \"1\", [1], {\"a\": 1}]");
    for (const JsonValue& other : others.getArray ())
    {
        ASSERT_TRUE (!other.isInt ());
    }

    const JsonValue value = parseJson ("1e3");
    ASSERT_TRUE (!value.isIntegralNumber () && !fits<int> (value));
    ASSERT_EQ (value.getDouble (), 1000);
}

static void
testStrings ()
{
    // Short and long strings are stored in different ways.
    for (std::size_t size = 0; size < 100; ++size)
    {
        std::string text (size, 'x');
        if (size > 1)
        {
            text[1] = '\0';
        }
        JsonValue value (text);
        JsonValue copy (value);
        ASSERT_TRUE (value.getString () == text && copy.getString () == text);
        ASSERT_EQ (copy.getString ().data () == value.getString ().data (), false);
        JsonValue moved (std::move (value));
        ASSERT_TRUE (value.isNull () && moved.getString () == text);
        std::string out;
        moved.getString (out);
        ASSERT_EQ (out, text);

        const std::u16string text16 (size, u'\u4e2d');
        ASSERT_TRUE (Utf16JsonValue (text16).getString () == text16);
    }
}

static void
testContainers ()
{
    JsonValue root = JsonValue::createObject ();
    const JsonObject object = root.getObject ();
    ASSERT_EQ (object.set ("b", 1).getInt (), 1);
    object.set ("a", "text");
    object.set ("a key that is not short", JsonValue::createArray ());
    object.set ("b", 2);
    ASSERT_EQ (root.size (), 3u);
    ASSERT_EQ (root["b"].getInt (), 2);
    ASSERT_TRUE (object.begin ()->getKey () == "b");    // still in order

    const JsonArray array = root["a key that is not short"].getArray ();
    ASSERT_TRUE (array.empty () && array.capacity () == 0);
    array.push_back (true);
    array.push_back (1.5);
    array.push_back (root);     // a copy
    ASSERT_EQ (root["a key that is not short"].size (), 3u);
    ASSERT_EQ (root["a key that is not short"][2]["a key that is not short"].size (), 2u);
    ASSERT_TRUE (array.front ().getBool () && array.back ().isObject () && array.capacity () == 4);

    // Adding a member can move the others, and with them the array.
    ASSERT_TRUE (object.add ("z", "text").getString () == "text");
    ASSERT_TRUE (object.remove ("z"));
    const JsonArray moved = root["a key that is not short"].getArray ();

    ASSERT_TRUE (root.find ("c") == nullptr);
    const JsonValue& constant = root;
    ASSERT_TRUE (constant.find ("c") == nullptr && constant.find ("a") == root.find ("a"));
    ASSERT_TRUE (root.find (std::string ("a"))->getString () == "text");
    ASSERT_TRUE (getError ([&] { root["c"]; }) == JsonError::NOT_FOUND);
    ASSERT_TRUE (getError ([&] { moved[2]["a key that is not short"][2]; }) == JsonError::NOT_FOUND);
    ASSERT_EQ (root.size (), 3u);       // looking for a key does not add it

    // The key that is removed can be the one in the object.
    ASSERT_TRUE (object.remove (object.begin ()->getKey ()));
    ASSERT_TRUE (!object.remove ("b") && root.size () == 2);
    ASSERT_TRUE (object.begin ()->getKey () == "a");

    // Members can be copied or moved from another object.
    JsonValue from = parseJson ("{\"x\":\"a string that is not short\",\"y\":[1]}");
    object.reserve (8);
    ASSERT_EQ (object.capacity (), 8u);
    for (const auto& member : from.getObject ())
    {
        object.add (member.getKey (), member.getValue ());
    }
    ASSERT_TRUE (root.size () == 4 && from["x"].isString ());
    for (auto& member : from.getObject ())
    {
        object.add (member.getKey (), std::move (member.getValue ()));
    }
    ASSERT_TRUE (root.size () == 6 && root["y"][0].getInt () == 1 && from["x"].isNull ());
    ASSERT_TRUE (object.erase (object.begin ())->getKey () == "a key that is not short" && root.size () == 5);
    object.clear ();
    ASSERT_TRUE (object.empty () && object.capacity () == 8);

    // The last one of several counts, and all are there.
    JsonValue twice = parseJson ("{\"a\":1,\"b\":2,\"a\":3}");
    ASSERT_EQ (twice.size (), 3u);
    ASSERT_EQ (twice["a"].getInt (), 3);
    ASSERT_TRUE (twice.getObject ().remove ("a") && twice.size () == 1);

    // The key can be in any member that is removed or moved, as a key or a
    // value, and in the object or in its own memory.
    for (const std::string name : { "k", "a key that is not short" })
    {
        const std::string key = "\"" + name + "\"";
        const std::string json = "{\"a\":0," + key + ":1,\"b\":" + key + "," + key + ":" + key + "," + key +
                                 ":[2],\"c\":3," + key + ":4,\"d\":" + key + "}";
        const JsonValue expected = parseJson ("{\"a\":0,\"b\":" + key + ",\"c\":3,\"d\":" + key + "}");
        for (std::size_t i = 0; i < 8; ++i)
        {
            JsonValue many = parseJson (json);
            const JsonObject members = many.getObject ();
            const auto& member = members.begin ()[i];
            if (member.getKey () == name)
            {
                ASSERT_TRUE (members.remove (member.getKey ()));
                ASSERT_TRUE (toJson (many) == toJson (expected));
                many = parseJson (json);
            }
            const auto& other = many.getObject ().begin ()[i];
            if (other.getValue ().isString ())
            {
                ASSERT_TRUE (many.getObject ().remove (other.getValue ().getString ()));
                ASSERT_TRUE (toJson (many) == toJson (expected));
            }
        }
        JsonValue many = parseJson (json);
        ASSERT_TRUE (many.removePointer ("/" + name));
        ASSERT_TRUE (toJson (many) == toJson (expected));
        ASSERT_TRUE (!many.removePointer ("/" + name) && !many.removePointer ("/~0"));
    }

    // Long keys and keys that are not ASCII are cut in the message.
    JsonValue empty = JsonValue::createObject ();
    try
    {
        empty["a\n\x7f~"];
        ASSERT_TRUE (false);
    }
    catch (const JsonException& ex)
    {
        ASSERT_EQ (std::string (ex.what ()), "the object does not have the key \"a??~\"");
    }
    ASSERT_TRUE (getError ([&] { empty[std::string (1000, '\xff')]; }) == JsonError::NOT_FOUND);
}

static void
testAssign ()
{
    // = copies.  The original does not change.
    const std::string json = "{\"a\":[1,{\"b\":\"a string that is not short\"}],\"c\":null}";
    const JsonValue original = parseJson (json);
    JsonValue copy = original;
    copy["a"][1]["b"] = 5;
    copy["c"] = copy["a"];
    ASSERT_TRUE (original["a"][1]["b"].getString () == "a string that is not short");
    ASSERT_TRUE (original["c"].isNull ());
    ASSERT_EQ (copy["c"][1]["b"].getInt (), 5);

    // Values can be assigned to what they are in, and to what is in them.
    JsonValue value = original;
    value = value["a"];
    ASSERT_EQ (value.size (), 2u);
    value = std::move (value[1]);
    ASSERT_TRUE (value["b"].getString () == "a string that is not short");
    value["b"] = value;
    ASSERT_TRUE (value["b"]["b"].isString ());
    JsonValue& same = value;
    value = same;
    ASSERT_TRUE (value["b"].isObject ());
    value = std::move (same);
    ASSERT_TRUE (value["b"].isObject ());
}

static void
testReadValue ()
{
    // Only a part of a document.
    MemorySource source ("{\"skip\":[1,2],\"items\":[{\"id\":1},{\"id\":2},3],\"last\":\"x\"}");
    JsonReader<MemorySource> reader (source);
    reader.next ();
    reader.next ();
    ASSERT_EQ (readValue (reader).size (), 2u);         // at a key
    ASSERT_TRUE (reader.getEvent () == Event::END_ARRAY);
    reader.next ();
    reader.next ();
    int sum = 0;
    while (reader.next () != Event::END_ARRAY)          // at each element
    {
        const JsonValue item = readValue (reader);
        sum += item.isObject () ? item["id"].getInt<int> () : item.getInt<int> ();
    }
    ASSERT_EQ (sum, 6);
    ASSERT_TRUE (getError ([&] { readValue (reader); }) == JsonError::STATE);
    reader.next ();
    ASSERT_TRUE (readValue (reader).getString () == "x");
    reader.next ();
    ASSERT_TRUE (!reader.hasNext ());

    // Errors.
    ASSERT_TRUE (getError ([] { parseJson ("[1, 2"); }) == JsonError::UNEXPECTED_EOF);
    ASSERT_TRUE (getError ([] { parseJson ("{\"a\":}"); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([] { parseJson ("1 2"); }) == JsonError::SYNTAX);
    ASSERT_TRUE (getError ([] { parseJson (""); }) == JsonError::UNEXPECTED_EOF);

    // The levels are limited, so that input cannot overflow the stack.
    const std::size_t max = cookjson::DEFAULT_MAX_DEPTH;
    const JsonValue deep = parseJson (std::string (max, '[') + std::string (max, ']'));
    const JsonValue copy = deep;
    ASSERT_EQ (copy.size (), 1u);
    ASSERT_TRUE (getError ([&] { parseJson (std::string (max + 1, '[') + std::string (max + 1, ']')); }) == JsonError::DEPTH);
    ASSERT_TRUE (getError ([&] { parseJson (std::string (1000000, '[')); }) == JsonError::DEPTH);
    MemorySource levels ("[[1]]");
    JsonReader<MemorySource> limited (levels);
    ASSERT_TRUE (getError ([&] { readValue (limited, 1); }) == JsonError::DEPTH);

    const Utf16JsonValue wide = parseJson (u"{\"\\u4e2d\": [\"x\", 1]}");
    ASSERT_EQ (wide[u"\u4e2d"][1].getInt (), 1);
}

static const char MEMORY_JSON[] =
    "{\"a key that is not short\":[\"a string that is not short\",{\"a\":[[],{}]},1.5],\"b\":\"another string, also long\"}";

// A counting allocator without state, so that values free themselves.
static std::size_t statelessCount;

template<class T>
struct StatelessAllocator
{
    typedef T value_type;

    StatelessAllocator () {}
    template<class U>
    StatelessAllocator (const StatelessAllocator<U>&) {}

    T* allocate (std::size_t size) { ++statelessCount; return std::allocator<T> ().allocate (size); }
    void deallocate (T* ptr, std::size_t size) { --statelessCount; std::allocator<T> ().deallocate (ptr, size); }

    template<class U>
    bool operator== (const StatelessAllocator<U>&) const { return true; }
    template<class U>
    bool operator!= (const StatelessAllocator<U>&) const { return false; }
};

static void
testStatelessMemory ()
{
    typedef cookjson::BasicJsonValue<char, StatelessAllocator<char> > Value;
    static_assert (Value::FREES_MEMORY, "the allocator has no state");
    {
        MemorySource source (MEMORY_JSON);
        JsonReader<MemorySource, StatelessAllocator<char> > reader (source);
        Value value = readValue (reader);
        ASSERT_TRUE (statelessCount > 0);
        Value copy = value;
        copy["a key that is not short"].getArray ().push_back (Value ("a long string to add at the end"));
        copy.getObject ().add ("another key that is long", Value ("and a long value"));
        copy.setPointer ("/c/0/a long key for the pointer", value);
        ASSERT_TRUE (copy.removePointer ("/a key that is not short/1"));
        ASSERT_TRUE (copy.getObject ().remove ("b"));
        copy["c"].getArray ().pop_back ();
        copy["c"].getArray ().clear ();
        copy = value;
        value = std::move (copy["a key that is not short"]);
        ASSERT_TRUE (value.size () == 3);
    }
    ASSERT_EQ (statelessCount, 0u);
}

static void
testMemory ()
{
    typedef TestAllocator<int> Allocator;   // has to be rebound
    typedef JsonReader<MemorySource, Allocator> TestReader;
    typedef cookjson::BasicJsonValue<char, Allocator> Value;
    static_assert (!Value::FREES_MEMORY, "a TestAllocator has state");

    Heap heap = { 0, 0, 1000000 };
    Heap other = { 0, 0, 1000000 };
    {
        MemorySource source (MEMORY_JSON);
        TestReader reader (source, Allocator (heap));
        Value value = readValue (reader);
        const std::size_t needed = heap.bytes;
        ASSERT_TRUE (needed > 0);

        // A copy with another allocator does not change the original.
        Value copy (value, Allocator (other));
        ASSERT_TRUE (copy == value && heap.bytes == needed && other.bytes > 0);
        copy.getObject ().add ("another key that is long", Value ("and a long value", Allocator (other)),
                               Allocator (other));
        copy["a key that is not short"].getArray ().push_back (Value (1), Allocator (other));
        ASSERT_TRUE (copy != value && heap.bytes == needed);

        // Moving and swapping do not allocate.
        const std::size_t otherBytes = other.bytes;
        Value moved (std::move (copy));
        std::swap (moved, copy);
        ASSERT_TRUE (moved.isNull () && copy.size () == 3 && other.bytes == otherBytes);
        copy.destroy (Allocator (other));
        ASSERT_TRUE (copy.isNull ());
        ASSERT_EQ (other.count, 0u);
        ASSERT_EQ (other.bytes, 0u);

        // JSON Pointers create keys, objects and arrays with the allocator given.
        Value root = Value::createObject ();
        root.setPointer ("/first", Value (0), Allocator (other));
        root.setPointer ("/short/0/a long key for the heap", Value (1), Allocator (other));
        ASSERT_TRUE (other.count > 0);
        ASSERT_TRUE (root.findPointer ("/short/0/a long key for the heap")->getInt<int> () == 1);
        root.setPointer ("/kept", Value (2), Allocator (other));
        // A value that is removed is not freed, so it is moved out first.  Its
        // key is short, and has no memory.
        Value removed (std::move (root["short"]));
        ASSERT_TRUE (root.removePointer ("/short"));
        // Members before the one that is removed stay, and those after it move.
        ASSERT_TRUE (root.size () == 2 && root["first"].getInt<int> () == 0 && root["kept"].getInt<int> () == 2);
        removed.destroy (Allocator (other));
        root.destroy (Allocator (other));
        ASSERT_EQ (other.count, 0u);
        ASSERT_EQ (other.bytes, 0u);

        value.destroy (Allocator (heap));
    }
    ASSERT_EQ (heap.count, 0u);
    ASSERT_EQ (heap.bytes, 0u);

    // A key with escapes is written into the memory of the object, which is
    // all that is allocated, and is freed if the object cannot grow.
    {
        const std::string text = "~a/key that is not short~";
        const char* const pointer = "/~0a~1key that is not short~0";
        Value root = Value::createObject ();
        other.limit = text.size ();
        bool failed = false;
        try
        {
            root.createPointer (pointer, Allocator (other));
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        ASSERT_TRUE (failed && root.size () == 0 && other.count == 0);
        other.limit = 1000000;
        root.createPointer (pointer, Allocator (other));
        ASSERT_EQ (other.count, 2u);
        ASSERT_TRUE (root.getObject ().begin ()->getKey () == text);
        root.destroy (Allocator (other));
        ASSERT_EQ (other.count, 0u);
        ASSERT_EQ (other.bytes, 0u);
    }

    // Nothing is lost if the memory is not enough, at any point.
    int failures = 0;
    for (heap.limit = 0; ; heap.limit += 8)
    {
        bool failed = false;
        try
        {
            MemorySource source (MEMORY_JSON);
            TestReader reader (source, Allocator (heap));
            Value value = readValue (reader);
            value.destroy (Allocator (heap));
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        ASSERT_EQ (heap.count, 0u);
        ASSERT_EQ (heap.bytes, 0u);
        if (!failed)
        {
            break;
        }
        ++failures;
    }
    ASSERT_TRUE (failures > 10);

    // The same for a copy.
    {
        heap.limit = 1000000;
        MemorySource source (MEMORY_JSON);
        TestReader reader (source, Allocator (heap));
        Value value = readValue (reader);
        const std::size_t count = heap.count;
        const std::size_t bytes = heap.bytes;
        failures = 0;
        for (heap.limit = bytes; ; heap.limit += 8)
        {
            try
            {
                Value copy (value, Allocator (heap));
                copy.destroy (Allocator (heap));
                break;
            }
            catch (const std::bad_alloc&)
            {
                ++failures;
            }
            ASSERT_EQ (heap.count, count);
            ASSERT_EQ (heap.bytes, bytes);
        }
        ASSERT_TRUE (failures > 5);
        value.destroy (Allocator (heap));
    }
    ASSERT_EQ (heap.count, 0u);

    // A new key is freed again if the object cannot grow.
    {
        heap.limit = 1000000;
        Value object = Value::createObject ();
        for (int i = 0; i < 4; ++i)
        {
            object.getObject ().add (std::to_string (i), Value (i), Allocator (heap));
        }
        ASSERT_EQ (object.getObject ().capacity (), 4u);
        const std::size_t count = heap.count;
        const std::size_t bytes = heap.bytes;
        const char* const key = "a key that is too long to be short";
        heap.limit = bytes + std::strlen (key);
        bool failed = false;
        try
        {
            object.getObject ().add (key, Value (4), Allocator (heap));
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        ASSERT_TRUE (failed);
        ASSERT_EQ (heap.count, count);
        ASSERT_EQ (heap.bytes, bytes);
        ASSERT_EQ (object.size (), 4u);
        object.destroy (Allocator (heap));
    }
    ASSERT_EQ (heap.count, 0u);
}

// A value that is passed to a function is freed if the function throws, since
// the caller does not have it any more.
template<class Function>
static void
checkValueFreed (const char* json, Function function)
{
    typedef TestAllocator<int> Allocator;
    typedef cookjson::BasicJsonValue<char, Allocator> Value;
    Heap heap = { 0, 0, 1000000 };
    const Allocator allocator (heap);
    MemorySource source (json);
    JsonReader<MemorySource, Allocator> reader (source, allocator);
    Value root = readValue (reader);
    Value before (root, allocator);
    Value list = Value::createArray ();
    list.getArray ().push_back (Value ("a string that is not short", allocator), allocator);
    const std::size_t listCount = heap.count;
    int failures = 0;
    for (std::size_t room = 0; ; room += 8)
    {
        Value value (list, allocator);
        const std::size_t count = heap.count;
        ASSERT_TRUE (count > listCount);
        heap.limit = heap.bytes + room;
        bool failed = false;
        try
        {
            ASSERT_TRUE (function (root, std::move (value), allocator) == list);
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        heap.limit = 1000000;
        if (!failed)
        {
            ASSERT_TRUE (root != before && heap.count >= count);
            break;
        }
        ++failures;
        ASSERT_TRUE (value.isNull () && root == before);
        ASSERT_EQ (heap.count, listCount);
    }
    ASSERT_TRUE (failures > 0);
    root.destroy (allocator);
    list.destroy (allocator);
    before.destroy (allocator);
    ASSERT_EQ (heap.count, 0u);
    ASSERT_EQ (heap.bytes, 0u);
}

static void
testValueFreed ()
{
    typedef TestAllocator<int> Allocator;
    typedef cookjson::BasicJsonValue<char, Allocator> Value;
    checkValueFreed ("[]", [] (Value& root, Value&& value, const Allocator& allocator) -> Value&
    {
        return root.getArray ().push_back (std::move (value), allocator);
    });
    checkValueFreed ("{}", [] (Value& root, Value&& value, const Allocator& allocator) -> Value&
    {
        return root.getObject ().add ("a key that is not short", std::move (value), allocator);
    });
    checkValueFreed ("{}", [] (Value& root, Value&& value, const Allocator& allocator) -> Value&
    {
        return root.getObject ().set ("a key that is not short", std::move (value), allocator);
    });
    checkValueFreed ("{}", [] (Value& root, Value&& value, const Allocator& allocator) -> Value&
    {
        return root.setPointer ("/a key that is not short/0", std::move (value), allocator);
    });

    // A pointer that cannot be set.
    Heap heap = { 0, 0, 1000000 };
    const Allocator allocator (heap);
    Value root = Value::createObject ();
    root.setPointer ("/number", Value (1), allocator);
    root.setPointer ("/list/0", Value (2), allocator);
    const std::size_t count = heap.count;
    for (const char* const pointer : { "number", "/number/a", "/list/7" })
    {
        bool failed = false;
        try
        {
            root.setPointer (pointer, Value ("a string that is not short", allocator), allocator);
        }
        catch (const JsonException&)
        {
            failed = true;
        }
        ASSERT_TRUE (failed);
        ASSERT_EQ (heap.count, count);
    }
    root.destroy (allocator);
    ASSERT_EQ (heap.count, 0u);
    ASSERT_EQ (heap.bytes, 0u);
}

// An allocator that cannot count as many items as a std::size_t.
static void
testSmallAllocator ()
{
    typedef cookjson::BasicJsonValue<char, SmallAllocator<char> > Value;
    const auto isOutOfMemory = [] (const std::function<void ()>& function)
    {
        try
        {
            function ();
        }
        catch (const std::bad_alloc&)
        {
            return true;
        }
        return false;
    };
    const std::string text (65535, 'a');
    const std::string longer (65536 + 100, 'a');
    ASSERT_TRUE (Value (text).getString () == text);
    ASSERT_TRUE (isOutOfMemory ([&] { Value value (longer); }));

    Value list = Value::createArray ();
    list.getArray ().push_back (1);
    ASSERT_TRUE (isOutOfMemory ([&] { list.getArray ().reserve (65536 + 1); }));
    ASSERT_TRUE (isOutOfMemory ([&] { for (;;) { list.getArray ().push_back (2); } }));
    ASSERT_TRUE (list.size () > 1000 && list[0].getInt () == 1);
    ASSERT_TRUE (list[list.size () - 1].getInt () == 2);

    // The stack of the values that are read
    std::string json = "[0";
    for (int i = 0; i < 70000; ++i)
    {
        json += ",0";
    }
    json += ']';
    ASSERT_TRUE (isOutOfMemory ([&]
    {
        MemorySource source (json);
        JsonReader<MemorySource, SmallAllocator<char> > reader (source);
        readValue (reader);
    }));
}

// The most items in a string, array or object.
static void
testLimits ()
{
    // Less than there is already changes nothing.
    {
        JsonValue grown = JsonValue::createArray ();
        grown.getArray ().reserve (8);
        grown.getArray ().push_back (1);
        grown.getArray ().reserve (2);
        ASSERT_TRUE (grown.getArray ().capacity () == 8 && grown[0].getInt<int> () == 1);
        JsonValue members = JsonValue::createObject ();
        members.getObject ().reserve (8);
        members.getObject ().add ("a", 1);
        members.getObject ().reserve (2);
        ASSERT_TRUE (members.getObject ().capacity () == 8 && members["a"].getInt<int> () == 1);
    }
    // Only when std::size_t can count more.
    if (sizeof (std::size_t) <= 4)
    {
        return;
    }
    const std::size_t tooMany = static_cast<std::size_t> (JsonValue::MAX_SIZE) + 1;
    JsonValue array = JsonValue::createArray ();
    ASSERT_TRUE (getError ([&] { array.getArray ().reserve (tooMany); }) == JsonError::RANGE);
    JsonValue object = JsonValue::createObject ();
    ASSERT_TRUE (getError ([&] { object.getObject ().reserve (tooMany); }) == JsonError::RANGE);
    ASSERT_TRUE (array.getArray ().capacity () == 0 && object.getObject ().capacity () == 0);
    // The text is not read before its size is checked.
    const char text[] = "x";
    ASSERT_TRUE (getError ([&] { JsonValue value (StringRef (text, tooMany)); }) == JsonError::RANGE);
}

// The stack of readValue () grows for long arrays and objects.
static void
testLongContainers ()
{
    std::string json = "[[";
    for (int i = 0; i < 100; ++i)
    {
        json += (i ? ",{\"" : "{\"") + std::to_string (i) + "\":[" + std::to_string (i) + "]}";
    }
    json += "]]";
    const JsonValue value = parseJson (json);
    const JsonValue::ConstArray items = value[0].getArray ();
    ASSERT_EQ (items.size (), 100u);
    ASSERT_EQ (items.capacity (), 100u);
    ASSERT_TRUE (items[99]["99"][0].getInt<int> () == 99);
    ASSERT_TRUE (cookjson::toJson (value) == json);
}

// The values that are moved out of members stay usable.
static void
testMovedMembers ()
{
    JsonValue from = parseJson ("{\"a\": 1, \"a string that is not short\": 2}");
    JsonValue to = JsonValue::createObject ();
    for (auto& member : from.getObject ())
    {
        to.getObject ().add (member.getKey (), std::move (member.getValue ()));
    }
    ASSERT_EQ (to["a string that is not short"].getInt<int> (), 2);

    const JsonObject members = from.getObject ();
    ASSERT_EQ (members.size (), 2u);
    ASSERT_TRUE (from["a"].isNull ());
    members.set ("a", 3);
    ASSERT_EQ (from["a"].getInt<int> (), 3);
    ASSERT_TRUE (members.remove ("a string that is not short"));
    ASSERT_EQ (members.size (), 1u);
}

// These would be null pointers for a string, or characters.
static void
testRejected ()
{
    typedef std::allocator<char> Allocator;
    ASSERT_TRUE ((std::is_constructible<JsonValue, const char*, Allocator>::value));
    ASSERT_TRUE ((!std::is_constructible<JsonValue, std::nullptr_t, Allocator>::value));
    ASSERT_TRUE ((std::is_constructible<JsonValue, std::nullptr_t>::value));
    ASSERT_TRUE ((!std::is_constructible<JsonValue, char>::value));
    ASSERT_TRUE ((!std::is_constructible<JsonValue, char16_t>::value));
#ifdef __cpp_char8_t
    ASSERT_TRUE ((!std::is_constructible<JsonValue, char8_t>::value));
#endif
    ASSERT_TRUE (JsonValue (0).isInt<int> ());
    ASSERT_EQ (parseJson ("[5]")[0].getInt<int> (), 5);
}

static bool
isEqual (const JsonValue& a, const JsonValue& b)
{
    const bool equal = a == b;
    ASSERT_EQ (b == a, equal);
    ASSERT_EQ (a != b, !equal);
    ASSERT_EQ (b != a, !equal);
    return equal;
}

static bool
isEqual (const char* a, const char* b)
{
    return isEqual (parseJson (a), parseJson (b));
}

static void
testCompare ()
{
    // Each is only equal to itself.
    const char* different[] =
    {
        "null", "false", "true", "0", "1", "-1", "0.5", "9223372036854775807", "9223372036854775808",
        "-9223372036854775808", "18446744073709551615", "18446744073709551616", "1e300", "\"\"", "\"0\"", "\"null\"",
        "\"a long text that needs memory\"", "\"a long text that needs memorY\"", "[]", "[0]", "[0, 0]", "[[]]",
        "{}", "{\"a\": 0}", "{\"b\": 0}", "{\"a\": 1}", "{\"a\": 0, \"b\": 0}", "{\"a\": 0, \"a\": 0}",
        "{\"a\": 0, \"a\": 1}", "{\"a\": 1, \"a\": 0}", "{\"a\": 0, \"a\": 0, \"b\": 0}", "{\"a\": 0, \"b\": 0, \"b\": 0}"
    };
    for (const char* a : different)
    {
        for (const char* b : different)
        {
            ASSERT_EQ (isEqual (a, b), a == b);
        }
    }

    // Numbers have the same value, however they are written.
    ASSERT_TRUE (isEqual ("2", "2.0"));
    ASSERT_TRUE (isEqual ("2.0", "20e-1"));
    ASSERT_TRUE (isEqual ("0", "-0"));
    ASSERT_TRUE (isEqual ("-0", "-0.0"));
    ASSERT_TRUE (isEqual ("1e20", "100000000000000000000"));
    ASSERT_TRUE (isEqual ("9223372036854775808", "9223372036854775808.0"));
    ASSERT_TRUE (isEqual ("-9223372036854775808", "-9223372036854775808.0"));
    ASSERT_TRUE (isEqual (JsonValue (5u), JsonValue (static_cast<signed char> (5))));
    // These are the same after converting them to double.
    ASSERT_TRUE (!isEqual ("9007199254740993", "9007199254740992.0"));
    ASSERT_TRUE (!isEqual ("9223372036854775807", "9223372036854775808.0"));
    ASSERT_TRUE (!isEqual ("9223372036854775809", "9223372036854775808.0"));
    ASSERT_TRUE (!isEqual ("18446744073709551615", "18446744073709551616.0"));
    ASSERT_TRUE (!isEqual ("2", "2.5"));
    ASSERT_TRUE (!isEqual ("-2", "-2.5"));
    const double infinity = std::numeric_limits<double>::infinity ();
    const double nan = std::numeric_limits<double>::quiet_NaN ();
    ASSERT_TRUE (isEqual (infinity, infinity));
    ASSERT_TRUE (!isEqual (infinity, -infinity));
    ASSERT_TRUE (!isEqual (infinity, 1));
    ASSERT_TRUE (!isEqual (nan, nan));
    ASSERT_TRUE (!isEqual (nan, 0));
    ASSERT_TRUE (!isEqual (nan, UINT64_MAX));

    // The order of the keys does not matter, but that of the same key does.
    ASSERT_TRUE (isEqual ("{\"a\": 1, \"bb\": 2, \"c\": [3]}", "{\"c\": [3], \"a\": 1, \"bb\": 2}"));
    ASSERT_TRUE (isEqual ("{\"x\": 0, \"a\": 1, \"b\": 2, \"a\": 3}", "{\"x\": 0, \"b\": 2, \"a\": 1, \"a\": 3}"));
    ASSERT_TRUE (!isEqual ("{\"a\": 1, \"b\": 2, \"a\": 3}", "{\"b\": 2, \"a\": 3, \"a\": 1}"));
    ASSERT_TRUE (!isEqual ("{\"a\": 1, \"b\": 2}", "{\"b\": 1, \"a\": 2}"));
    ASSERT_TRUE (!isEqual ("[1, 2]", "[2, 1]"));
    JsonValue forward = JsonValue::createObject ();
    JsonValue backward = JsonValue::createObject ();
    for (int i = 0; i < 20000; ++i)
    {
        forward.getObject ().add (std::to_string (i), i);
        backward.getObject ().add (std::to_string (19999 - i), 19999 - i);
    }
    ASSERT_TRUE (isEqual (forward, backward));
    backward["77"] = 0;
    ASSERT_TRUE (!isEqual (forward, backward));

    // with anything that converts to a value
    const JsonValue root = parseJson ("{\"a\": 0, \"b\": \"text\", \"c\": [null, true]}");
    ASSERT_TRUE (root["a"] == 0 && 0 == root["a"] && root["a"] != 1 && root["a"] != false);
    ASSERT_TRUE (root["b"] == "text" && root["b"] == std::string ("text") && root["b"] == StringRef ("text"));
    ASSERT_TRUE (root["c"][0] == nullptr && root["c"][1] == true && root["c"][1] != nullptr);
    ASSERT_TRUE (root.getObject () == parseJson ("{\"c\": [null, true], \"b\": \"text\", \"a\": 0}").getObject ());
    ASSERT_TRUE (root.getObject () != JsonValue::createObject ().getObject ());
    ASSERT_TRUE (root["c"].getArray () != JsonValue::createArray ().getArray ());
    ASSERT_TRUE (parseJson (u"{\"a\": 1, \"b\": \"x\"}") == parseJson (u"{\"b\": \"x\", \"a\": 1}"));
}

static void
testPointerEdits ()
{
    JsonValue root = parseJson ("{\"a\": [1, 2], \"b\": {\"c\": 3}, \"s\": \"x\", \"n\": null, \"m~n\": 4, \"d\": 1, \"d\": 2}");
    const JsonValue original = root;

    // existing values
    ASSERT_TRUE (&root.createPointer ("") == &root);
    ASSERT_TRUE (&root.createPointer ("/a/1") == &root["a"][1]);
    ASSERT_TRUE (&root.createPointer ("/m~0n") == &root["m~n"]);
    ASSERT_TRUE (&root.createPointer ("/d") == root.find ("d"));
    ASSERT_TRUE (root == original);

    // new values
    ASSERT_TRUE (root.createPointer ("/a/2").isNull ());
    ASSERT_TRUE (root.createPointer ("/a/-").isNull ());
    root.setPointer ("/a/-", 5);
    root.setPointer ("/b/c", "y");
    root.setPointer ("/b/e/f", true);
    root.setPointer ("/b/g/0/h", 6);
    root.setPointer ("/b/i/-/-", 7);
    root.setPointer ("/b/j/5", 8);
    root.setPointer ("/n/x~1y", 9);
    root.setPointer ("/z~0", 10);
    root.setPointer ("/", 11);
    ASSERT_TRUE (root == parseJson ("{\"a\": [1, 2, null, null, 5], \"b\": {\"c\": \"y\", \"e\": {\"f\": true},"
                                    " \"g\": [{\"h\": 6}], \"i\": [[7]], \"j\": {\"5\": 8}}, \"s\": \"x\","
                                    " \"n\": {\"x/y\": 9}, \"m~n\": 4, \"d\": 1, \"d\": 2, \"z~\": 10, \"\": 11}"));
    ASSERT_EQ (root.setPointer ("/d", 3).getInt<int> (), 3);
    ASSERT_TRUE (*root.find ("d") == 3);
    ASSERT_TRUE (root.getObject ().size () == 9);

    JsonValue null;
    null.setPointer ("/0/k", 1);
    ASSERT_TRUE (null == parseJson ("[{\"k\": 1}]"));
    JsonValue scalar (1);
    scalar.setPointer ("", "whole");
    ASSERT_TRUE (scalar == JsonValue ("whole"));

    // Nothing is changed if it fails.
    const JsonValue before = root;
    for (const char* pointer : { "/s/x", "/b/c/x", "/a/0/x", "/b/e/f/x/y" })
    {
        ASSERT_TRUE (getError ([&] { root.setPointer (pointer, 1); }) == JsonError::STATE);
    }
    for (const char* pointer : { "/a/6", "/a/x", "/a/01", "/a/-1", "/a/", "/a/99999999999999999999999/b", "/b/g/2/x" })
    {
        ASSERT_TRUE (getError ([&] { root.setPointer (pointer, 1); }) == JsonError::NOT_FOUND);
    }
    for (const char* pointer : { "a", "/a~", "/~2" })
    {
        ASSERT_TRUE (getError ([&] { root.setPointer (pointer, 1); }) == JsonError::SYNTAX);
        ASSERT_TRUE (getError ([&] { root.removePointer (pointer); }) == JsonError::SYNTAX);
    }
    ASSERT_TRUE (root == before);

    // remove
    ASSERT_TRUE (root.removePointer ("/a/0"));
    ASSERT_TRUE (root.removePointer ("/a/3"));
    ASSERT_TRUE (!root.removePointer ("/a/3"));
    ASSERT_TRUE (!root.removePointer ("/a/-"));
    ASSERT_TRUE (!root.removePointer ("/a/x"));
    ASSERT_TRUE (root.removePointer ("/d"));
    ASSERT_TRUE (root.find ("d") == nullptr);
    ASSERT_TRUE (root.removePointer ("/n/x~1y"));
    ASSERT_TRUE (root.removePointer ("/b/i/0/0"));
    ASSERT_TRUE (root.removePointer ("/z~0"));
    ASSERT_TRUE (root.removePointer ("/"));
    ASSERT_TRUE (!root.removePointer ("/"));
    ASSERT_TRUE (!root.removePointer ("/x/y"));
    ASSERT_TRUE (!root.removePointer ("/s/0"));
    ASSERT_TRUE (!root.removePointer ("/b/c/x"));
    ASSERT_TRUE (root.removePointer ("/b"));
    ASSERT_TRUE (getError ([&] { root.removePointer (""); }) == JsonError::STATE);
    ASSERT_TRUE (root == parseJson ("{\"a\": [2, null, null], \"s\": \"x\", \"n\": {}, \"m~n\": 4}"));

    // The pointer can be a string in the value that is changed, which moves
    // when it grows.
    for (const std::string pointer : { "/a/b", "/x", "/0/0/c", "/a~1b/~0", "/a key that is not short/b" })
    {
        const std::string json = "{\"p\":\"" + pointer + "\"}";
        JsonValue expected = parseJson (json);
        expected.setPointer (pointer, 1);
        JsonValue self = parseJson (json);
        JsonValue& created = self.createPointer (self["p"].getString ());
        ASSERT_TRUE (created.isNull () && &created == self.findPointer (pointer));
        created = 1;
        ASSERT_TRUE (self == expected);
        self = parseJson (json);
        self.setPointer (self["p"].getString (), 1);
        ASSERT_TRUE (self == expected);
    }
    JsonValue list = parseJson ("[\"/-/a/b\"]");
    list.setPointer (list[0].getString (), 1);
    ASSERT_TRUE (list == parseJson ("[\"/-/a/b\",{\"a\":{\"b\":1}}]"));

    // Nothing is lost if the memory is not enough, at any point.
    {
        typedef cookjson::BasicJsonValue<char, TestAllocator<int> > Value;
        Heap heap = { 0, 0, 0 };
        const TestAllocator<int> allocator (heap);
        const char* const pointer = "/a key that is not short/0/another long key/b";
        for (const bool null : { false, true })
        {
            const Value before = null ? Value () : Value::createObject ();
            int failures = 0;
            heap.limit = 0;
            for (bool failed = true; failed; heap.limit += 8)
            {
                Value root (before, allocator);
                try
                {
                    root.createPointer (pointer, allocator);
                    failed = false;
                }
                catch (const std::bad_alloc&)
                {
                    ++failures;
                    ASSERT_TRUE (root == before && heap.count == 0);
                }
                root.destroy (allocator);
                ASSERT_TRUE (heap.count == 0 && heap.bytes == 0);
            }
            ASSERT_TRUE (failures > 5);
        }
    }

    // UTF-16, and an allocator for the new values
    Utf16JsonValue wide;
    wide.setPointer (u"/a~1b/-", Utf16JsonValue (u"\u00e9"));
    ASSERT_TRUE (wide == parseJson (u"{\"a/b\": [\"\u00e9\"]}"));
    ASSERT_TRUE (wide.removePointer (u"/a~1b/0"));
    ASSERT_TRUE (wide == parseJson (u"{\"a/b\": []}"));
}

static void
testPointer ()
{
    // the document of RFC 6901
    JsonValue root = parseJson ("{ \"foo\": [\"bar\", \"baz\"], \"\": 0, \"a/b\": 1, \"c%d\": 2, \"e^f\": 3, \"g|h\": 4,"
                                " \"i\\\\j\": 5, \"k\\\"l\": 6, \" \": 7, \"m~n\": 8 }");
    ASSERT_TRUE (root.findPointer ("") == &root);
    ASSERT_TRUE (root.findPointer ("/foo") == &root["foo"]);
    ASSERT_TRUE (root.findPointer ("/foo/0") == &root["foo"][0]);
    ASSERT_TRUE (root.findPointer ("/foo/1") == &root["foo"][1]);
    const char* pointers[] = { "/", "/a~1b", "/c%d", "/e^f", "/g|h", "/i\\j", "/k\"l", "/ ", "/m~0n" };
    for (int i = 0; i < 9; ++i)
    {
        ASSERT_EQ (root.findPointer (pointers[i])->getInt<int> (), i);
    }

    // not there
    for (const char* pointer : { "/foo/2", "/foo/10", "/foo/00", "/foo/01", "/foo/-", "/foo/-1", "/foo/+1", "/foo/", "/foo/x",
                                 "/foo/1x", "/foo/18446744073709551616", "/foo/18446744073709551617", "/foo/0/0", "/x",
                                 "/x/y", "//", "/a~0b", "/a~1", "/a~1bc", "/m~1n", "/foo/~00" })
    {
        ASSERT_TRUE (root.findPointer (pointer) == nullptr);
    }
    // not valid, even where nothing is looked up
    for (const char* pointer : { "foo", "foo/0", " /foo", "#/foo", "/m~n", "/m~", "/m~2", "/x/y/~" })
    {
        ASSERT_TRUE (getError ([&] { root.findPointer (pointer); }) == JsonError::SYNTAX);
    }

    // large arrays, the last of several keys, and ~01 for ~1
    JsonValue other = parseJson ("{ \"a\": { \"x\": 1 }, \"a\": { \"x\": 2 }, \"~1\": 3, \"~/\": 4, \"~/\": 5 }");
    ASSERT_TRUE (*other.findPointer ("/a/x") == 2);
    ASSERT_TRUE (*other.findPointer ("/~01") == 3);
    ASSERT_TRUE (*other.findPointer ("/~0~1") == 5);
    *other.findPointer ("/a/x") = JsonValue::createArray ();
    for (int i = 0; i < 1234; ++i)
    {
        other["a"]["x"].getArray ().push_back (i);
    }
    const JsonValue& constant = other;
    ASSERT_TRUE (*constant.findPointer ("/a/x/1233") == 1233);
    ASSERT_TRUE (*constant.findPointer ("/a/x/999") == 999);
    ASSERT_TRUE (constant.findPointer ("/a/x/1234") == nullptr);
    ASSERT_TRUE (constant.findPointer ("/a/x/1239") == nullptr);
    ASSERT_TRUE (constant.findPointer ("/a/x/12330") == nullptr);
    // only a part of a text, which is not NUL terminated
    ASSERT_TRUE (constant.findPointer (StringRef ("/a/x/12", 4))->isArray ());

    const Utf16JsonValue wide = parseJson (u"{ \"a/\u00e9\": [ 7 ] }");
    ASSERT_TRUE (*wide.findPointer (u"/a~1\u00e9/0") == 7);
}

// The files of the cookjson repository give the same as the events.
static void
testFiles (const std::string& dir)
{
    for (const char* name : { "binary", "complex1", "complex1_pretty", "large", "long", "nested1", "nested2", "number",
                              "number2", "number3", "number4", "string", "string2", "string3", "string4", "types" })
    {
        const std::string path = dir + "/" + name + ".json";
        std::string expected;
        {
            std::ifstream stream (path.c_str (), std::ios::binary);
            cookjson::StreamSource<> source (stream);
            JsonReader<cookjson::StreamSource<> > reader (source);
            expected = describeEvents (reader);
        }
        std::ifstream stream (path.c_str (), std::ios::binary);
        cookjson::StreamSource<> source (stream, 100);
        JsonReader<cookjson::StreamSource<> > reader (source);
        const JsonValue value = readValue (reader);
        reader.finish ();
        std::string out;
        describe (value, out);
        ASSERT_TRUE (out == expected);
        std::string copied;
        describe (JsonValue (value), copied);
        ASSERT_TRUE (copied == expected);
        ASSERT_TRUE (JsonValue (value) == value);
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
    testTypes ();
    testNumbers ();
    testStrings ();
    testContainers ();
    testAssign ();
    testReadValue ();
    testStatelessMemory ();
    testMemory ();
    testValueFreed ();
    testSmallAllocator ();
    testMovedMembers ();
    testLimits ();
    testLongContainers ();
    testRejected ();
    testCompare ();
    testPointer ();
    testPointerEdits ();
    testFiles (argv[1]);
    std::cout << "All tests passed." << std::endl;
    return 0;
}
