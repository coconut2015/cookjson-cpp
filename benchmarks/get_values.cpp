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
 * Benchmark: get the values
 *
 * This parses a document in memory, and gets the text of every key and string
 * and the value of every number.  It is what most programs do.
 *
 *   cookjson                calls next () for each token, then getString (),
 *                           getInt () or getDouble ().  Doubles are exact.
 *   RapidJSON exact         calls a handler with each value.  Doubles are
 *                           exact with kParseFullPrecisionFlag, so this does
 *                           the same work as cookjson.
 *   RapidJSON exact pull    is the same, but the caller asks for each token
 *                           with IterativeParseNext ().
 *   RapidJSON default       is faster with decimals, but their last digits
 *                           can be wrong.
 *   RapidJSON in-situ       is like the default, but changes the strings in
 *                           the input instead of copying them.  The input has
 *                           to be copied first to parse it again, and the
 *                           time includes that.
 *
 * Each runs with UTF-8 and UTF-16.
 */
#include <cstring>
#include <stdexcept>

#include <rapidjson/error/en.h>
#include <rapidjson/reader.h>

#include <cookjson.h>

#include "benchmark.h"

// This is not an anonymous namespace, since that makes the compiler inline
// more of RapidJSON, which then is up to 3 times slower with nested arrays.
namespace get_values
{

// -- cookjson ---------------------------------------------------------------

template<class Char>
Result
cookjsonValues (const std::basic_string<Char>& json)
{
    typedef cookjson::BasicMemorySource<Char> Source;

    Source source (json.data (), json.size ());
    cookjson::JsonParser<Source> parser (source);

    Result result;
    while (parser.hasNext ())
    {
        ++result.tokens;
        switch (parser.next ())
        {
            case cookjson::Event::KEY_NAME:
            case cookjson::Event::VALUE_STRING:
            {
                const auto text = parser.getString ();
                result.addText (text.data (), text.size ());
                break;
            }
            case cookjson::Event::VALUE_NUMBER:
                // Integers of up to 18 characters always fit in 64 bits.
                if (parser.isIntegralNumber () && parser.getString ().size () <= 18)
                {
                    result.sum += static_cast<double> (parser.template getInt<std::int64_t> ());
                }
                else
                {
                    result.sum += parser.getDouble ();
                }
                break;
            default:
                break;
        }
    }
    parser.finish ();
    return result;
}

// -- RapidJSON --------------------------------------------------------------

// The encoding for a character type.
template<class Char>
struct EncodingOf;
template<>
struct EncodingOf<char> { typedef rapidjson::UTF8<char> type; };
template<>
struct EncodingOf<char16_t> { typedef rapidjson::UTF16<char16_t> type; };

// RapidJSON calls Default () for the tokens that have no function here.
template<class Encoding>
struct ValueHandler : public rapidjson::BaseReaderHandler<Encoding, ValueHandler<Encoding> >
{
    typedef typename Encoding::Ch   Ch;
    typedef rapidjson::SizeType     SizeType;

    Result  result;

    bool Default () { ++result.tokens; return true; }

    bool Key (const Ch* text, SizeType size, bool) { result.addText (text, size); return Default (); }
    bool String (const Ch* text, SizeType size, bool) { result.addText (text, size); return Default (); }

    bool Int (int value) { return addNumber (value); }
    bool Uint (unsigned value) { return addNumber (value); }
    bool Int64 (std::int64_t value) { return addNumber (static_cast<double> (value)); }
    bool Uint64 (std::uint64_t value) { return addNumber (static_cast<double> (value)); }
    bool Double (double value) { return addNumber (value); }
    bool addNumber (double value) { result.sum += value; return Default (); }
};

template<class Reader>
void
checkError (const Reader& reader)
{
    if (reader.HasParseError ())
    {
        throw std::runtime_error (rapidjson::GetParseError_En (reader.GetParseErrorCode ()));
    }
}

// FLAGS selects how numbers are converted.
template<unsigned FLAGS, class Char>
Result
rapidjsonValues (const std::basic_string<Char>& json)
{
    typedef typename EncodingOf<Char>::type Encoding;

    rapidjson::GenericStringStream<Encoding> stream (json.c_str ());
    rapidjson::GenericReader<Encoding, Encoding> reader;

    ValueHandler<Encoding> handler;
    reader.template Parse<FLAGS> (stream, handler);
    checkError (reader);
    return handler.result;
}

template<unsigned FLAGS, class Char>
Result
rapidjsonPullValues (const std::basic_string<Char>& json)
{
    typedef typename EncodingOf<Char>::type Encoding;

    rapidjson::GenericStringStream<Encoding> stream (json.c_str ());
    rapidjson::GenericReader<Encoding, Encoding> reader;

    ValueHandler<Encoding> handler;
    reader.IterativeParseInit ();
    while (!reader.IterativeParseComplete ())
    {
        reader.template IterativeParseNext<FLAGS> (stream, handler);
    }
    checkError (reader);
    return handler.result;
}

// The copy has space for the document and a NUL.
template<class Char>
Result
rapidjsonInsituValues (const std::basic_string<Char>& json, std::vector<Char>& copy)
{
    typedef typename EncodingOf<Char>::type Encoding;

    std::memcpy (copy.data (), json.c_str (), copy.size () * sizeof (Char));
    rapidjson::GenericInsituStringStream<Encoding> stream (copy.data ());
    rapidjson::GenericReader<Encoding, Encoding> reader;

    ValueHandler<Encoding> handler;
    reader.template Parse<rapidjson::kParseInsituFlag> (stream, handler);
    checkError (reader);
    return handler.result;
}

// -- benchmark --------------------------------------------------------------

template<class Char>
void
addRow (Table& table, const std::string& name, const std::basic_string<Char>& json)
{
    // static, since MSVC cannot use them in a lambda otherwise
    static const unsigned EXACT = rapidjson::kParseFullPrecisionFlag;
    static const unsigned DEFAULT = rapidjson::kParseDefaultFlags;
    std::vector<Char> copy (json.size () + 1);

    table.add (name, json.size () * sizeof (Char),
    {
        makeCase ("cookjson", true, [&] { return cookjsonValues (json); }),
        makeCase ("RapidJSON exact", true, [&] { return rapidjsonValues<EXACT> (json); }),
        makeCase ("RapidJSON exact pull", true, [&] { return rapidjsonPullValues<EXACT> (json); }),
        makeCase ("RapidJSON default", false, [&] { return rapidjsonValues<DEFAULT> (json); }),
        makeCase ("RapidJSON in-situ", false, [&] { return rapidjsonInsituValues (json, copy); })
    });
}

}   // namespace get_values

void
getValues (const std::vector<Input>& inputs)
{
    using namespace get_values;

    Table utf8 ("UTF-8, get the values");
    for (const Input& input : inputs)
    {
        addRow (utf8, input.name, input.json);
    }
    Table utf16 ("UTF-16, get the values");
    for (const Input& input : inputs)
    {
        if (!input.json16.empty ())
        {
            addRow (utf16, input.name, input.json16);
        }
    }
}
