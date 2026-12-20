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
 * Benchmark: read files and streams
 *
 * This gets every string and number like get_values.cpp, but reads the
 * document from a C FILE or a std::istream instead of memory.  The parsers
 * then cannot see the whole document, and have to handle tokens that are in
 * two parts of it.
 *
 *   cookjson     uses FileSource and StreamSource.  Strings that are in one
 *                part are not copied.
 *   RapidJSON    uses FileReadStream and IStreamWrapper, with exact numbers.
 *                It copies every string.
 *
 * Both have a buffer of 64 KB.  The FILE is a temporary file that the
 * operating system has in its cache, and the istream is in memory, so this
 * does not measure the disk.  It only uses some documents, in UTF-8.
 */
#include <cstdio>
#include <sstream>
#include <stdexcept>

#include <rapidjson/error/en.h>
#include <rapidjson/filereadstream.h>
#include <rapidjson/istreamwrapper.h>
#include <rapidjson/reader.h>

#include <cookjson.h>

#include "benchmark.h"

// This is not an anonymous namespace, since that makes the compiler inline
// more of RapidJSON, which then is up to 3 times slower with nested arrays.
namespace read_files
{

const std::size_t BUFFER_SIZE = 65536;

// -- cookjson ---------------------------------------------------------------

template<class Source>
Result
cookjsonValues (Source& source)
{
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

Result
cookjsonFile (std::FILE* file)
{
    std::rewind (file);
    cookjson::FileSource<> source (file, BUFFER_SIZE);
    return cookjsonValues (source);
}

Result
cookjsonStream (std::istream& stream)
{
    stream.clear ();
    stream.seekg (0);
    cookjson::StreamSource<> source (stream, BUFFER_SIZE);
    return cookjsonValues (source);
}

// -- RapidJSON --------------------------------------------------------------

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

template<class Stream>
Result
rapidjsonValues (Stream& stream)
{
    rapidjson::Reader reader;
    ValueHandler<rapidjson::UTF8<> > handler;
    reader.Parse<rapidjson::kParseFullPrecisionFlag> (stream, handler);
    if (reader.HasParseError ())
    {
        throw std::runtime_error (rapidjson::GetParseError_En (reader.GetParseErrorCode ()));
    }
    return handler.result;
}

Result
rapidjsonFile (std::FILE* file, std::vector<char>& buffer)
{
    std::rewind (file);
    rapidjson::FileReadStream stream (file, buffer.data (), buffer.size ());
    return rapidjsonValues (stream);
}

Result
rapidjsonStream (std::istream& input, std::vector<char>& buffer)
{
    input.clear ();
    input.seekg (0);
    rapidjson::IStreamWrapper stream (input, buffer.data (), buffer.size ());
    return rapidjsonValues (stream);
}

}   // namespace read_files

// -- benchmark --------------------------------------------------------------

void
readFiles (const std::vector<Input>& inputs)
{
    using namespace read_files;

    Table table ("UTF-8, get the values from a FILE or istream");
    for (const Input& input : inputs)
    {
        if (input.name != "records" && input.name != "short decimals" && input.name != "long strings")
        {
            continue;
        }
        std::FILE* const file = std::tmpfile ();
        if (file == nullptr || std::fwrite (input.json.data (), 1, input.json.size (), file) != input.json.size ())
        {
            fail ("cannot write a temporary file");
        }
        std::istringstream stream (input.json);
        std::vector<char> buffer (BUFFER_SIZE);     // the sources of cookjson have their own

        table.add (input.name, input.json.size (),
        {
            makeCase ("cookjson FILE", true, [&] { return cookjsonFile (file); }),
            makeCase ("RapidJSON FILE", true, [&] { return rapidjsonFile (file, buffer); }),
            makeCase ("cookjson istream", true, [&] { return cookjsonStream (stream); }),
            makeCase ("RapidJSON istream", true, [&] { return rapidjsonStream (stream, buffer); })
        });
        std::fclose (file);
    }
}
