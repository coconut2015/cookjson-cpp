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
 * Benchmark: find the tokens
 *
 * This checks the syntax of a document in memory and counts its tokens: the
 * keys, the values, and the start and end of each object and array.  It does
 * not look at the text of strings, and does not convert numbers.  It shows
 * the speed of the parser itself.
 *
 *   cookjson          calls next () for each token.
 *   RapidJSON         calls a handler for each token.  It converts numbers by
 *                     default, so kParseNumbersAsStringsFlag turns that off.
 *   RapidJSON pull    is the same, but the caller asks for each token with
 *                     IterativeParseNext ().  This is the closest to cookjson.
 *
 * Each runs with UTF-8 and UTF-16.
 */
#include <stdexcept>

#include <rapidjson/error/en.h>
#include <rapidjson/reader.h>

#include <cookjson.h>

#include "benchmark.h"

// This is not an anonymous namespace, since that makes the compiler inline
// more of RapidJSON, which then is up to 3 times slower with nested arrays.
namespace find_tokens
{

// -- cookjson ---------------------------------------------------------------

template<class Char>
Result
cookjsonTokens (const std::basic_string<Char>& json)
{
    typedef cookjson::BasicMemorySource<Char> Source;

    Source source (json.data (), json.size ());
    cookjson::JsonParser<Source> parser (source);

    Result result;
    while (parser.hasNext ())
    {
        parser.next ();
        ++result.tokens;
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
struct TokenHandler : public rapidjson::BaseReaderHandler<Encoding, TokenHandler<Encoding> >
{
    Result  result;

    bool
    Default ()
    {
        ++result.tokens;
        return true;
    }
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

template<class Char>
Result
rapidjsonTokens (const std::basic_string<Char>& json)
{
    typedef typename EncodingOf<Char>::type Encoding;

    rapidjson::GenericStringStream<Encoding> stream (json.c_str ());
    rapidjson::GenericReader<Encoding, Encoding> reader;

    TokenHandler<Encoding> handler;
    reader.template Parse<rapidjson::kParseNumbersAsStringsFlag> (stream, handler);
    checkError (reader);
    return handler.result;
}

template<class Char>
Result
rapidjsonPullTokens (const std::basic_string<Char>& json)
{
    typedef typename EncodingOf<Char>::type Encoding;

    rapidjson::GenericStringStream<Encoding> stream (json.c_str ());
    rapidjson::GenericReader<Encoding, Encoding> reader;

    TokenHandler<Encoding> handler;
    reader.IterativeParseInit ();
    while (!reader.IterativeParseComplete ())
    {
        reader.template IterativeParseNext<rapidjson::kParseNumbersAsStringsFlag> (stream, handler);
    }
    checkError (reader);
    return handler.result;
}

// -- benchmark --------------------------------------------------------------

template<class Char>
void
addRow (Table& table, const std::string& name, const std::basic_string<Char>& json)
{
    table.add (name, json.size () * sizeof (Char),
    {
        makeCase ("cookjson", true, [&] { return cookjsonTokens (json); }),
        makeCase ("RapidJSON", true, [&] { return rapidjsonTokens (json); }),
        makeCase ("RapidJSON pull", true, [&] { return rapidjsonPullTokens (json); })
    });
}

}   // namespace find_tokens

void
findTokens (const std::vector<Input>& inputs)
{
    using namespace find_tokens;

    Table utf8 ("UTF-8, find the tokens");
    for (const Input& input : inputs)
    {
        addRow (utf8, input.name, input.json);
    }
    Table utf16 ("UTF-16, find the tokens");
    for (const Input& input : inputs)
    {
        if (!input.json16.empty ())
        {
            addRow (utf16, input.name, input.json16);
        }
    }
}
