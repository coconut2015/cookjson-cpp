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
 * Compares the speed of CookJson and RapidJSON.
 *
 *     benchmark [-t milliseconds] [file.json ...]
 *
 * It uses generated documents, which are always the same, and the given
 * files.  Each parser has to find the same content before it is measured.
 *
 * The results are the fastest of several samples.  The samples of the parsers
 * take turns, so that a change in the speed of the machine affects all.
 */
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include <rapidjson/error/en.h>
#include <rapidjson/filereadstream.h>
#include <rapidjson/istreamwrapper.h>
#include <rapidjson/reader.h>

#include <cookjson.h>

static const std::size_t FILE_BUFFER_SIZE = 65536;
static const int SAMPLES = 15;
static double sampleSeconds = 0.004;

// -- results ----------------------------------------------------------------

// What a parser found.  This also keeps the compiler from removing the work.
struct Result
{
    std::uint64_t   tokens;
    std::uint64_t   units;      // the total size of the strings
    std::uint64_t   check;      // some of the characters
    double          sum;        // of the numbers

    Result () : tokens (0), units (0), check (0), sum (0) {}

    template<class Char>
    void
    addText (const Char* text, std::size_t size)
    {
        units += size;
        if (size > 0)
        {
            check += static_cast<std::uint64_t> (text[0]) * 31 + static_cast<std::uint64_t> (text[size - 1]);
        }
    }
};

static volatile std::uint64_t sink;

static void
fail (const std::string& msg)
{
    std::cerr << msg << std::endl;
    std::exit (1);
}

// -- CookJson ---------------------------------------------------------------

// Only checks the syntax and finds the tokens.
template<class Source>
static Result
cookScan (Source& source)
{
    Result result;
    cookjson::JsonParser<Source> parser (source);
    while (parser.hasNext ())
    {
        parser.next ();
        ++result.tokens;
    }
    parser.finish ();
    return result;
}

// Also gets every string and number.
template<class Parser>
static Result
cookValues (Parser& parser)
{
    Result result;
    while (parser.hasNext ())
    {
        ++result.tokens;
        switch (parser.next ())
        {
            case cookjson::Event::KEY_NAME:
            case cookjson::Event::VALUE_STRING:
            {
                const typename Parser::string_ref_type text = parser.getString ();
                result.addText (text.data (), text.size ());
                break;
            }
            case cookjson::Event::VALUE_NUMBER:
                // 18 characters always fit in 64 bits.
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

template<class Source>
static Result
cookSourceValues (Source& source)
{
    cookjson::JsonParser<Source> parser (source);
    return cookValues (parser);
}

// -- RapidJSON --------------------------------------------------------------

template<class Char>
struct Encoding;
template<>
struct Encoding<char>
{
    typedef rapidjson::UTF8<char> type;
};
template<>
struct Encoding<char16_t>
{
    typedef rapidjson::UTF16<char16_t> type;
};

// Counts the tokens.
template<class CharType>
struct ScanHandler
{
    typedef CharType Ch;
    Result  result;

    bool add () { ++result.tokens; return true; }
    bool Null () { return add (); }
    bool Bool (bool) { return add (); }
    bool Int (int) { return add (); }
    bool Uint (unsigned) { return add (); }
    bool Int64 (std::int64_t) { return add (); }
    bool Uint64 (std::uint64_t) { return add (); }
    bool Double (double) { return add (); }
    bool RawNumber (const Ch*, rapidjson::SizeType, bool) { return add (); }
    bool String (const Ch*, rapidjson::SizeType, bool) { return add (); }
    bool Key (const Ch*, rapidjson::SizeType, bool) { return add (); }
    bool StartObject () { return add (); }
    bool EndObject (rapidjson::SizeType) { return add (); }
    bool StartArray () { return add (); }
    bool EndArray (rapidjson::SizeType) { return add (); }
};

// Does the same as cookValues ().
template<class CharType>
struct ValuesHandler
{
    typedef CharType Ch;
    Result  result;

    bool add () { ++result.tokens; return true; }
    bool addNumber (double value) { result.sum += value; return add (); }
    bool addText (const Ch* text, std::size_t size) { result.addText (text, size); return add (); }
    bool Null () { return add (); }
    bool Bool (bool) { return add (); }
    bool Int (int value) { return addNumber (value); }
    bool Uint (unsigned value) { return addNumber (value); }
    bool Int64 (std::int64_t value) { return addNumber (static_cast<double> (value)); }
    bool Uint64 (std::uint64_t value) { return addNumber (static_cast<double> (value)); }
    bool Double (double value) { return addNumber (value); }
    bool RawNumber (const Ch*, rapidjson::SizeType, bool) { return add (); }
    bool String (const Ch* text, rapidjson::SizeType size, bool) { return addText (text, size); }
    bool Key (const Ch* text, rapidjson::SizeType size, bool) { return addText (text, size); }
    bool StartObject () { return add (); }
    bool EndObject (rapidjson::SizeType) { return add (); }
    bool StartArray () { return add (); }
    bool EndArray (rapidjson::SizeType) { return add (); }
};

template<class Reader>
static void
checkReader (const Reader& reader)
{
    if (reader.HasParseError ())
    {
        fail (std::string ("RapidJSON: ") + rapidjson::GetParseError_En (reader.GetParseErrorCode ()));
    }
}

template<unsigned FLAGS, class Handler, class Reader, class Stream>
static Result
rapidParse (Reader& reader, Stream& stream)
{
    Handler handler;
    reader.template Parse<FLAGS> (stream, handler);
    checkReader (reader);
    return handler.result;
}

// The pull API of RapidJSON.
template<unsigned FLAGS, class Handler, class Reader, class Stream>
static Result
rapidPull (Reader& reader, Stream& stream)
{
    Handler handler;
    reader.IterativeParseInit ();
    while (!reader.IterativeParseComplete ())
    {
        reader.template IterativeParseNext<FLAGS> (stream, handler);
    }
    checkReader (reader);
    return handler.result;
}

// -- measuring --------------------------------------------------------------

struct Case
{
    std::string                             name;
    std::function<Result (std::uint64_t)>   run;    // parse this many times
    bool                                    exact;  // whether the numbers are exact
    bool                                    values; // whether it gets the values
    double                                  best;   // seconds for parsing once
};

// The loop is in the function, so that its call does not matter.
template<class Function>
static Case
makeCase (const std::string& name, bool values, bool exact, Function function)
{
    Case item;
    item.name = name;
    item.run = [function] (std::uint64_t count)
    {
        Result result;
        for (std::uint64_t i = 0; i < count; ++i)
        {
            result = function ();
            sink = result.tokens + result.units + result.check + static_cast<std::uint64_t> (result.sum != 0);
        }
        return result;
    };
    item.exact = exact;
    item.values = values;
    item.best = 0;
    return item;
}

static double
measure (const Case& item, std::uint64_t count)
{
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now ();
    item.run (count);
    return std::chrono::duration<double> (std::chrono::steady_clock::now () - start).count ();
}

// Check that all cases agree with the first one that gets the values.
static void
checkCases (const std::string& input, const std::vector<Case>& cases)
{
    const Case* reference = nullptr;
    for (const Case& item : cases)
    {
        if (item.values && item.exact)
        {
            reference = &item;
            break;
        }
    }
    const Result expected = reference->run (1);
    for (const Case& item : cases)
    {
        const Result result = item.run (1);
        bool same = result.tokens == expected.tokens;
        if (item.values)
        {
            const double tolerance = item.exact ? 0 : std::fabs (expected.sum) * 1e-9;
            same = same && result.units == expected.units && result.check == expected.check &&
                   std::fabs (result.sum - expected.sum) <= tolerance;
        }
        if (!same)
        {
            fail (input + ": the result of " + item.name + " is different from " + reference->name);
        }
    }
}

// Returns the largest difference between the best and the median sample.
static double
runCases (std::vector<Case>& cases)
{
    std::vector<std::uint64_t> counts;
    std::vector<std::vector<double> > samples (cases.size ());
    for (const Case& item : cases)
    {
        std::uint64_t count = 1;
        double seconds = measure (item, count);
        while (seconds < sampleSeconds / 4)
        {
            count *= 2;
            seconds = measure (item, count);
        }
        counts.push_back ((std::max) (count, static_cast<std::uint64_t> (static_cast<double> (count) * sampleSeconds / seconds)));
    }
    for (int i = 0; i < SAMPLES; ++i)
    {
        for (std::size_t j = 0; j < cases.size (); ++j)
        {
            samples[j].push_back (measure (cases[j], counts[j]) / static_cast<double> (counts[j]));
        }
    }
    double spread = 0;
    for (std::size_t j = 0; j < cases.size (); ++j)
    {
        std::sort (samples[j].begin (), samples[j].end ());
        cases[j].best = samples[j][0];
        spread = (std::max) (spread, samples[j][samples[j].size () / 2] / samples[j][0] - 1);
    }
    return spread;
}

// -- inputs -----------------------------------------------------------------

struct Input
{
    std::string     name;
    std::string     json;
    std::u16string  json16;     // empty if it is not valid UTF-8
};

// Convert to UTF-16, or return an empty string if it is not valid UTF-8.
static std::u16string
toUtf16 (const std::string& str)
{
    std::u16string result;
    for (std::size_t i = 0; i < str.size ();)
    {
        const unsigned char first = static_cast<unsigned char> (str[i++]);
        const int extra = first < 0x80 ? 0 : first < 0xc0 ? -1 : first < 0xe0 ? 1 : first < 0xf0 ? 2 : first < 0xf8 ? 3 : -1;
        if (extra < 0 || str.size () - i < static_cast<std::size_t> (extra))
        {
            return std::u16string ();
        }
        std::uint32_t code = extra == 0 ? first : first & (0x3fu >> extra);
        for (int j = 0; j < extra; ++j)
        {
            const unsigned char next = static_cast<unsigned char> (str[i++]);
            if ((next & 0xc0) != 0x80)
            {
                return std::u16string ();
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
    return result;
}

// The same numbers on every machine, unlike the standard distributions.
class Random
{
public:
    Random () : m_state (88172645463325252ull) {}

    std::uint64_t
    next ()
    {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 7;
        m_state ^= m_state << 17;
        return m_state;
    }

    std::uint64_t below (std::uint64_t limit) { return next () % limit; }

private:
    std::uint64_t   m_state;
};

static std::string
words (Random& random, std::size_t size)
{
    static const char* const list[] = { "the", "parser", "reads", "json", "quickly", "from", "memory", "and", "returns", "events" };
    std::string str;
    while (str.size () < size)
    {
        str += list[random.below (10)];
        str += ' ';
    }
    return str;
}

static std::string
record (Random& random, bool pretty)
{
    const std::string line = pretty ? "\n        " : "";
    const std::string colon = pretty ? ": " : ":";
    char price[32];
    std::snprintf (price, sizeof (price), "%d.%02d", static_cast<int> (random.below (1000)), static_cast<int> (random.below (100)));
    return "{" + line + "\"id\"" + colon + std::to_string (random.below (1000000000)) +
           "," + line + "\"name\"" + colon + "\"" + words (random, 12) + "\"" +
           "," + line + "\"active\"" + colon + (random.below (2) ? "true" : "false") +
           "," + line + "\"price\"" + colon + price +
           "," + line + "\"parent\"" + colon + "null" +
           "," + line + "\"tags\"" + colon + "[\"" + words (random, 4) + "\", \"caf\xc3\xa9\"]" +
           "," + line + "\"text\"" + colon + "\"" + words (random, 60) + "\\n\"" + (pretty ? "\n    }" : "}");
}

// An array of about 1 MB.
template<class Function>
static Input
makeArray (const std::string& name, const std::string& separator, Function element)
{
    Random random;
    Input input;
    input.name = name;
    input.json = "[";
    while (input.json.size () < 1000000)
    {
        if (input.json.size () > 1)
        {
            input.json += separator;
        }
        input.json += element (random);
    }
    input.json += "]";
    return input;
}

static std::vector<Input>
makeInputs ()
{
    std::vector<Input> inputs;
    {
        Random random;
        Input input;
        input.name = "one small record";
        input.json = record (random, false);
        inputs.push_back (input);
    }
    inputs.push_back (makeArray ("records", ",", [] (Random& r) { return record (r, false); }));
    inputs.push_back (makeArray ("records, indented", ",\n    ", [] (Random& r) { return record (r, true); }));
    inputs.push_back (makeArray ("integers", ",", [] (Random& r)
    {
        return (r.below (4) == 0 ? "-" : "") + std::to_string (r.next () >> (2 + r.below (62)));
    }));
    inputs.push_back (makeArray ("short decimals", ",", [] (Random& r)
    {
        char text[40];
        std::snprintf (text, sizeof (text), "%d.%04d", static_cast<int> (r.below (2000)) - 1000, static_cast<int> (r.below (10000)));
        return std::string (text);
    }));
    inputs.push_back (makeArray ("17 digit decimals", ",", [] (Random& r)
    {
        char text[40];
        std::snprintf (text, sizeof (text), "%.17g", static_cast<double> (r.next () >> 11) * 1e-14);
        return std::string (text);
    }));
    inputs.push_back (makeArray ("short strings", ",", [] (Random& r) { return "\"" + words (r, 1 + r.below (12)) + "\""; }));
    inputs.push_back (makeArray ("long strings", ",", [] (Random& r) { return "\"" + words (r, 1000) + "\""; }));
    inputs.push_back (makeArray ("escaped strings", ",", [] (Random& r)
    {
        return "\"" + words (r, 8) + "\\n\\t\\\"" + words (r, 8) + "\\\\\"";
    }));
    inputs.push_back (makeArray ("\\u escapes", ",", [] (Random&)
    {
        return std::string ("\"\\u4e2d\\u6587 \\u00e9\\u00e8 \\ud83d\\ude00\"");
    }));
    inputs.push_back (makeArray ("Chinese strings", ",", [] (Random& r)
    {
        std::string text = "\"";
        for (std::uint64_t i = 10 + r.below (40); i > 0; --i)
        {
            text += "\xe4\xb8\xad\xe6\x96\x87";
        }
        return text + "\"";
    }));
    inputs.push_back (makeArray ("nested arrays", ",", [] (Random& r)
    {
        const std::size_t depth = 1 + r.below (50);
        return std::string (depth, '[') + std::string (depth, ']');
    }));
    inputs.push_back (makeArray ("literals", ",", [] (Random& r)
    {
        static const char* const list[] = { "true", "false", "null" };
        return std::string (list[r.below (3)]);
    }));
    return inputs;
}

// -- cases ------------------------------------------------------------------

template<class Char>
static std::vector<Case>
memoryCases (const std::basic_string<Char>& json)
{
    typedef typename Encoding<Char>::type                   Enc;
    typedef rapidjson::GenericReader<Enc, Enc>              Reader;
    typedef rapidjson::GenericStringStream<Enc>             Stream;
    typedef rapidjson::GenericInsituStringStream<Enc>       InsituStream;
    typedef cookjson::BasicMemorySource<Char>               Source;
    typedef ScanHandler<Char>                               Scan;
    typedef ValuesHandler<Char>                             Values;
    const unsigned RAW = rapidjson::kParseNumbersAsStringsFlag;
    const unsigned EXACT = rapidjson::kParseFullPrecisionFlag;
    const unsigned INSITU = rapidjson::kParseInsituFlag;

    const Char* const data = json.c_str ();
    const std::size_t size = json.size ();

    std::vector<Case> cases;
    cases.push_back (makeCase ("cookjson", false, true, [=]
    {
        Source source (data, size);
        return cookScan (source);
    }));
    cases.push_back (makeCase ("RapidJSON", false, true, [=]
    {
        Stream stream (data);
        Reader reader;
        return rapidParse<RAW, Scan> (reader, stream);
    }));
    cases.push_back (makeCase ("RapidJSON pull", false, true, [=]
    {
        Stream stream (data);
        Reader reader;
        return rapidPull<RAW, Scan> (reader, stream);
    }));
    cases.push_back (makeCase ("cookjson", true, true, [=]
    {
        Source source (data, size);
        return cookSourceValues (source);
    }));
    cases.push_back (makeCase ("RapidJSON exact", true, true, [=]
    {
        Stream stream (data);
        Reader reader;
        return rapidParse<EXACT, Values> (reader, stream);
    }));
    cases.push_back (makeCase ("RapidJSON exact pull", true, true, [=]
    {
        Stream stream (data);
        Reader reader;
        return rapidPull<EXACT, Values> (reader, stream);
    }));
    cases.push_back (makeCase ("RapidJSON default", true, false, [=]
    {
        Stream stream (data);
        Reader reader;
        return rapidParse<rapidjson::kParseDefaultFlags, Values> (reader, stream);
    }));
    // This overwrites the input, so it includes the time to copy it.
    std::shared_ptr<std::vector<Char> > copy = std::make_shared<std::vector<Char> > (size + 1);
    cases.push_back (makeCase ("RapidJSON in-situ", true, false, [=]
    {
        std::memcpy (copy->data (), data, (size + 1) * sizeof (Char));
        InsituStream stream (copy->data ());
        Reader reader;
        return rapidParse<INSITU, Values> (reader, stream);
    }));
    return cases;
}

static std::vector<Case>
fileCases (std::FILE* file, std::istream& stream)
{
    const unsigned EXACT = rapidjson::kParseFullPrecisionFlag;
    std::shared_ptr<std::vector<char> > buffer = std::make_shared<std::vector<char> > (FILE_BUFFER_SIZE);

    std::vector<Case> cases;
    cases.push_back (makeCase ("cookjson FILE", true, true, [=]
    {
        std::rewind (file);
        cookjson::FileSource<> source (file, FILE_BUFFER_SIZE);
        return cookSourceValues (source);
    }));
    cases.push_back (makeCase ("RapidJSON FILE", true, true, [=]
    {
        std::rewind (file);
        rapidjson::FileReadStream input (file, buffer->data (), buffer->size ());
        rapidjson::Reader reader;
        return rapidParse<EXACT, ValuesHandler<char> > (reader, input);
    }));
    cases.push_back (makeCase ("cookjson istream", true, true, [=, &stream]
    {
        stream.clear ();
        stream.seekg (0);
        cookjson::StreamSource<> source (stream, FILE_BUFFER_SIZE);
        return cookSourceValues (source);
    }));
    cases.push_back (makeCase ("RapidJSON istream", true, true, [=, &stream]
    {
        stream.clear ();
        stream.seekg (0);
        rapidjson::IStreamWrapper input (stream, buffer->data (), buffer->size ());
        rapidjson::Reader reader;
        return rapidParse<EXACT, ValuesHandler<char> > (reader, input);
    }));
    return cases;
}

// -- allocations ------------------------------------------------------------

static std::uint64_t allocationCount;
static std::uint64_t allocationBytes;

static void*
countedAllocate (void* ptr, std::size_t size)
{
    ++allocationCount;
    allocationBytes += size;
    ptr = std::realloc (ptr, size);
    if (ptr == nullptr)
    {
        throw std::bad_alloc ();
    }
    return ptr;
}

template<class T>
struct CookAllocator
{
    typedef T value_type;

    CookAllocator () {}
    template<class U>
    CookAllocator (const CookAllocator<U>&) {}

    T* allocate (std::size_t size) { return static_cast<T*> (countedAllocate (nullptr, size * sizeof (T))); }
    void deallocate (T* ptr, std::size_t) { std::free (ptr); }
};

template<class T, class U>
static bool operator== (const CookAllocator<T>&, const CookAllocator<U>&) { return true; }
template<class T, class U>
static bool operator!= (const CookAllocator<T>&, const CookAllocator<U>&) { return false; }

struct RapidAllocator
{
    static const bool kNeedFree = true;

    void* Malloc (std::size_t size) { return size == 0 ? nullptr : countedAllocate (nullptr, size); }
    void*
    Realloc (void* ptr, std::size_t, std::size_t size)
    {
        if (size == 0)
        {
            std::free (ptr);
            return nullptr;
        }
        return countedAllocate (ptr, size);
    }
    static void Free (void* ptr) { std::free (ptr); }
};

static void
printAllocations (const std::vector<Input>& inputs)
{
    std::cout << "\n## Memory\n\nAllocations to parse a UTF-8 document and get its values.\n\n"
              << "| Input | cookjson | RapidJSON |\n| --- | ---: | ---: |\n";
    for (const Input& input : inputs)
    {
        std::cout << "| " << input.name;
        for (int i = 0; i < 2; ++i)
        {
            allocationCount = allocationBytes = 0;
            if (i == 0)
            {
                cookjson::MemorySource source (input.json.data (), input.json.size ());
                cookjson::JsonParser<cookjson::MemorySource, CookAllocator<char> > parser (source);
                cookValues (parser);
            }
            else
            {
                rapidjson::StringStream stream (input.json.c_str ());
                RapidAllocator allocator;
                rapidjson::GenericReader<rapidjson::UTF8<>, rapidjson::UTF8<>, RapidAllocator> reader (&allocator);
                rapidParse<rapidjson::kParseFullPrecisionFlag, ValuesHandler<char> > (reader, stream);
            }
            std::cout << " | " << allocationCount << " (" << allocationBytes << " B)";
        }
        std::cout << " |\n";
    }
}

// -- main -------------------------------------------------------------------

static double maxSpread;

static void
printHeader (const std::string& title, const std::vector<Case>& cases, std::size_t begin, std::size_t end)
{
    std::cout << "\n## " << title << "\n\n| Input |";
    for (std::size_t i = begin; i < end; ++i)
    {
        std::cout << ' ' << cases[i].name << " |";
    }
    std::cout << "\n| --- |";
    for (std::size_t i = begin; i < end; ++i)
    {
        std::cout << " ---: |";
    }
    std::cout << '\n';
}

static void
printRow (const std::string& name, std::size_t bytes, const std::vector<Case>& cases, std::size_t begin, std::size_t end)
{
    std::cout << "| " << name << " |";
    for (std::size_t i = begin; i < end; ++i)
    {
        std::cout << ' ' << static_cast<std::uint64_t> (static_cast<double> (bytes) / cases[i].best / 1e6 + 0.5) << " |";
    }
    std::cout << std::endl;
}

static void
printMemory (const std::string& encoding, const std::vector<std::string>& names, const std::vector<std::size_t>& sizes,
             const std::vector<std::vector<Case> >& results)
{
    const std::size_t scans = 3;
    printHeader (encoding + ", find the tokens", results[0], 0, scans);
    for (std::size_t i = 0; i < results.size (); ++i)
    {
        printRow (names[i], sizes[i], results[i], 0, scans);
    }
    printHeader (encoding + ", get the values", results[0], scans, results[0].size ());
    for (std::size_t i = 0; i < results.size (); ++i)
    {
        printRow (names[i], sizes[i], results[i], scans, results[i].size ());
    }
}

template<class Char>
static void
benchmarkMemory (const std::string& encoding, const std::vector<Input>& inputs, std::basic_string<Char> Input::* json)
{
    std::vector<std::string> names;
    std::vector<std::size_t> sizes;
    std::vector<std::vector<Case> > results;
    for (const Input& input : inputs)
    {
        if ((input.*json).empty ())
        {
            continue;
        }
        std::vector<Case> cases = memoryCases (input.*json);
        checkCases (input.name, cases);
        maxSpread = (std::max) (maxSpread, runCases (cases));
        names.push_back (input.name);
        sizes.push_back ((input.*json).size () * sizeof (Char));
        results.push_back (cases);
    }
    printMemory (encoding, names, sizes, results);
}

static void
benchmarkFiles (const std::vector<Input>& inputs)
{
    bool first = true;
    for (const Input& input : inputs)
    {
        if (input.name != "records" && input.name != "long strings" && input.name != "short decimals")
        {
            continue;
        }
        std::FILE* file = std::tmpfile ();
        if (file == nullptr || std::fwrite (input.json.data (), 1, input.json.size (), file) != input.json.size ())
        {
            fail ("cannot write a temporary file");
        }
        std::istringstream stream (input.json);
        std::vector<Case> cases = fileCases (file, stream);
        checkCases (input.name, cases);
        maxSpread = (std::max) (maxSpread, runCases (cases));
        if (first)
        {
            printHeader ("UTF-8, get the values from a FILE or istream", cases, 0, cases.size ());
            first = false;
        }
        printRow (input.name, input.json.size (), cases, 0, cases.size ());
        std::fclose (file);
    }
}

int
main (int argc, const char* argv[])
{
    std::vector<Input> inputs = makeInputs ();
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "-t") == 0 && i + 1 < argc)
        {
            sampleSeconds = std::atof (argv[++i]) / 1000;
            continue;
        }
        Input input;
        input.name = argv[i];
        input.name = input.name.substr (input.name.find_last_of ("/\\") + 1);
        std::ifstream stream (argv[i], std::ios::binary);
        std::ostringstream content;
        content << stream.rdbuf ();
        input.json = content.str ();
        if (input.json.empty ())
        {
            fail (std::string ("cannot read ") + argv[i]);
        }
        inputs.push_back (input);
    }
    if (!(sampleSeconds > 0))
    {
        fail ("the time must be positive");
    }
    for (Input& input : inputs)
    {
        input.json16 = toUtf16 (input.json);
    }

#ifndef NDEBUG
    std::cout << "This is not a release build, so the results do not mean much.\n\n";
#endif
    std::cout << "SIMD in RapidJSON: "
#if defined (RAPIDJSON_NEON)
              << "NEON"
#elif defined (RAPIDJSON_SSE42)
              << "SSE4.2"
#elif defined (RAPIDJSON_SSE2)
              << "SSE2"
#else
              << "off"
#endif
              << "\n\nSpeeds are in MB of input per second.  Higher is better.\n";

    try
    {
        benchmarkMemory ("UTF-8", inputs, &Input::json);
        benchmarkMemory ("UTF-16", inputs, &Input::json16);
        benchmarkFiles (inputs);
        printAllocations (inputs);
    }
    catch (const cookjson::JsonException& ex)
    {
        fail (std::string ("cookjson: ") + ex.what ());
    }
    std::cout << "\nThe median sample was at most " << static_cast<int> (maxSpread * 100 + 0.5)
              << "% slower than the fastest one.\n";
    return 0;
}
