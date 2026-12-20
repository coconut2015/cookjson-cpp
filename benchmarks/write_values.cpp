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

/*
 * Benchmark: write values
 *
 * This writes a document to a string in memory.  The time includes making the
 * string and the writer.
 *
 * The first two tables, for UTF-8 and UTF-16, measure only the writers.  Both
 * get the same keys, strings and numbers from a list.
 *
 *   cookjson                JsonWriter with a StringOutput.
 *   RapidJSON               Writer with a StringBuffer.
 *
 * The last table writes a DOM, so the time includes going through it.
 *
 *   cookjson                toJson () with a JsonValue.
 *   RapidJSON               Document::Accept () with a Writer.
 *
 * Both write doubles so that they are read as the same number again.  cookjson
 * always uses the fewest digits for that, and RapidJSON nearly always.
 * cookjson also checks that the calls make a valid document.  RapidJSON only
 * checks this with assertions, which a release build does not have.
 *
 * The sizes of the outputs can be a little different, so the speed of both is
 * for the size that cookjson writes.
 */
#include <stdexcept>

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <cookjson.h>

#include "benchmark.h"

// This is not an anonymous namespace, for the same reason as in the others.
namespace write_values
{

// -- the values -------------------------------------------------------------

enum class Type : unsigned char
{
    START_OBJECT,
    END_OBJECT,
    START_ARRAY,
    END_ARRAY,
    KEY,
    STRING,
    INT64,
    UINT64,
    DOUBLE,
    TRUE_VALUE,
    FALSE_VALUE,
    NULL_VALUE
};

struct Item
{
    Type            type;
    std::size_t     size;       // of the text
    union
    {
        std::size_t     text;   // where it starts
        std::int64_t    int64;
        std::uint64_t   uint64;
        double          number;
    };
};

// What to write, without the JSON around it.
template<class Char>
struct Values
{
    std::vector<Item>           items;
    std::basic_string<Char>     text;       // all strings, one after the other

    void
    add (Type type)
    {
        Item item = Item ();
        item.type = type;
        items.push_back (item);
    }

    void
    addText (Type type, const cookjson::BasicStringRef<Char>& str)
    {
        add (type);
        items.back ().size = str.size ();
        items.back ().text = text.size ();
        text.append (str.data (), str.size ());
    }

    void
    addValue (const cookjson::BasicJsonValue<Char>& value)
    {
        switch (value.getType ())
        {
            case cookjson::JsonType::OBJECT:
                add (Type::START_OBJECT);
                for (const auto& member : value.getObject ())
                {
                    addText (Type::KEY, member.getKey ());
                    addValue (member.getValue ());
                }
                add (Type::END_OBJECT);
                break;
            case cookjson::JsonType::ARRAY:
                add (Type::START_ARRAY);
                for (const auto& element : value.getArray ())
                {
                    addValue (element);
                }
                add (Type::END_ARRAY);
                break;
            case cookjson::JsonType::STRING:
                addText (Type::STRING, value.getString ());
                break;
            case cookjson::JsonType::NUMBER:
                if (value.template isInt<std::int64_t> ())
                {
                    add (Type::INT64);
                    items.back ().int64 = value.template getInt<std::int64_t> ();
                }
                else if (value.template isInt<std::uint64_t> ())
                {
                    add (Type::UINT64);
                    items.back ().uint64 = value.template getInt<std::uint64_t> ();
                }
                else
                {
                    add (Type::DOUBLE);
                    items.back ().number = value.getDouble ();
                }
                break;
            case cookjson::JsonType::BOOLEAN:
                add (value.getBool () ? Type::TRUE_VALUE : Type::FALSE_VALUE);
                break;
            case cookjson::JsonType::NULL_VALUE:
                add (Type::NULL_VALUE);
                break;
        }
    }
};

template<class Char>
Values<Char>
readValues (const std::basic_string<Char>& json)
{
    Values<Char> values;
    values.addValue (cookjson::parseJson (json));
    return values;
}

// Throw an exception if the document does not have these values.
template<class Char>
void
checkOutput (const std::basic_string<Char>& json, const Values<Char>& expected)
{
    const Values<Char> values = readValues (json);
    bool same = values.items.size () == expected.items.size () && values.text == expected.text;
    for (std::size_t i = 0; same && i < values.items.size (); ++i)
    {
        const Item& a = values.items[i];
        const Item& b = expected.items[i];
        // uint64 also has all bits of the other numbers.
        same = a.type == b.type && a.size == b.size && a.uint64 == b.uint64;
    }
    if (!same)
    {
        throw std::runtime_error ("the written document has other values");
    }
}

// The sizes can be different, so the result only has the first and last character.
template<class Char>
Result
getResult (const Char* json, std::size_t size)
{
    Result result;
    result.addText (json, size);
    result.units = 0;
    return result;
}

// -- cookjson ---------------------------------------------------------------

template<class Char>
std::basic_string<Char>
cookjsonWrite (const Values<Char>& values)
{
    typedef cookjson::BasicStringOutput<std::basic_string<Char> > Output;
    typedef cookjson::BasicStringRef<Char> StringRef;

    std::basic_string<Char> json;
    Output output (json);
    cookjson::JsonWriter<Output> writer (output);
    const Char* const text = values.text.data ();
    for (const Item& item : values.items)
    {
        switch (item.type)
        {
            case Type::START_OBJECT:    writer.startObject ();      break;
            case Type::END_OBJECT:      writer.endObject ();        break;
            case Type::START_ARRAY:     writer.startArray ();       break;
            case Type::END_ARRAY:       writer.endArray ();         break;
            case Type::KEY:             writer.writeKey (StringRef (text + item.text, item.size));  break;
            case Type::STRING:          writer.write (StringRef (text + item.text, item.size));     break;
            case Type::INT64:           writer.write (item.int64);  break;
            case Type::UINT64:          writer.write (item.uint64); break;
            case Type::DOUBLE:          writer.write (item.number); break;
            case Type::TRUE_VALUE:      writer.write (true);        break;
            case Type::FALSE_VALUE:     writer.write (false);       break;
            case Type::NULL_VALUE:      writer.write (nullptr);     break;
        }
    }
    writer.finish ();
    return json;
}

// -- RapidJSON --------------------------------------------------------------

// The encoding for a character type.
template<class Char>
struct EncodingOf;
template<>
struct EncodingOf<char> { typedef rapidjson::UTF8<char> type; };
template<>
struct EncodingOf<char16_t> { typedef rapidjson::UTF16<char16_t> type; };

template<class Char>
void
rapidjsonWrite (const Values<Char>& values, rapidjson::GenericStringBuffer<typename EncodingOf<Char>::type>& buffer)
{
    typedef typename EncodingOf<Char>::type Encoding;

    rapidjson::Writer<rapidjson::GenericStringBuffer<Encoding>, Encoding, Encoding> writer (buffer);
    const Char* const text = values.text.data ();
    for (const Item& item : values.items)
    {
        const rapidjson::SizeType size = static_cast<rapidjson::SizeType> (item.size);
        switch (item.type)
        {
            case Type::START_OBJECT:    writer.StartObject ();          break;
            case Type::END_OBJECT:      writer.EndObject ();            break;
            case Type::START_ARRAY:     writer.StartArray ();           break;
            case Type::END_ARRAY:       writer.EndArray ();             break;
            case Type::KEY:             writer.Key (text + item.text, size);        break;
            case Type::STRING:          writer.String (text + item.text, size);     break;
            case Type::INT64:           writer.Int64 (item.int64);      break;
            case Type::UINT64:          writer.Uint64 (item.uint64);    break;
            case Type::DOUBLE:          writer.Double (item.number);    break;
            case Type::TRUE_VALUE:      writer.Bool (true);             break;
            case Type::FALSE_VALUE:     writer.Bool (false);            break;
            case Type::NULL_VALUE:      writer.Null ();                 break;
        }
    }
}

void
rapidjsonWriteDom (const rapidjson::Document& document, rapidjson::StringBuffer& buffer)
{
    rapidjson::Writer<rapidjson::StringBuffer> writer (buffer);
    document.Accept (writer);
}

// -- benchmark --------------------------------------------------------------

template<class Char>
void
addRow (Table& table, const std::string& name, const std::basic_string<Char>& json)
{
    typedef rapidjson::GenericStringBuffer<typename EncodingOf<Char>::type> Buffer;

    const Values<Char> values = readValues (json);
    const std::basic_string<Char> written = cookjsonWrite (values);
    checkOutput (written, values);
    Buffer buffer;
    rapidjsonWrite (values, buffer);
    checkOutput (std::basic_string<Char> (buffer.GetString (), buffer.GetLength ()), values);

    table.add (name, written.size () * sizeof (Char),
    {
        makeCase ("cookjson", true, [&]
        {
            const std::basic_string<Char> output = cookjsonWrite (values);
            return getResult (output.data (), output.size ());
        }),
        makeCase ("RapidJSON", true, [&]
        {
            Buffer output;
            rapidjsonWrite (values, output);
            return getResult (output.GetString (), output.GetLength ());
        })
    });
}

void
addDomRow (Table& table, const std::string& name, const std::string& json)
{
    const cookjson::JsonValue value = cookjson::parseJson (json);
    rapidjson::Document document;
    document.Parse<rapidjson::kParseFullPrecisionFlag> (json.c_str ());
    if (document.HasParseError ())
    {
        throw std::runtime_error ("RapidJSON cannot read " + name);
    }

    const Values<char> values = readValues (json);
    const std::string written = cookjson::toJson (value);
    checkOutput (written, values);
    rapidjson::StringBuffer buffer;
    rapidjsonWriteDom (document, buffer);
    checkOutput (std::string (buffer.GetString (), buffer.GetSize ()), values);

    table.add (name, written.size (),
    {
        makeCase ("cookjson", true, [&]
        {
            const std::string output = cookjson::toJson (value);
            return getResult (output.data (), output.size ());
        }),
        makeCase ("RapidJSON", true, [&]
        {
            rapidjson::StringBuffer output;
            rapidjsonWriteDom (document, output);
            return getResult (output.GetString (), output.GetSize ());
        })
    });
}

}   // namespace write_values

void
writeValues (const std::vector<Input>& inputs)
{
    using namespace write_values;

    Table utf8 ("UTF-8, write the values");
    for (const Input& input : inputs)
    {
        addRow (utf8, input.name, input.json);
    }
    Table utf16 ("UTF-16, write the values");
    for (const Input& input : inputs)
    {
        if (!input.json16.empty ())
        {
            addRow (utf16, input.name, input.json16);
        }
    }
    Table dom ("UTF-8, write a DOM");
    for (const Input& input : inputs)
    {
        addDomRow (dom, input.name, input.json);
    }
}
