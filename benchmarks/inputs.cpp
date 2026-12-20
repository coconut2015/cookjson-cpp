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
 * The documents of the benchmarks.  One is a small record, and the others are
 * about 1 MB, each with mostly one kind of content.
 */
#include <cstdio>
#include <fstream>
#include <sstream>

#include "benchmark.h"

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

std::vector<Input>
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
    for (Input& input : inputs)
    {
        input.json16 = toUtf16 (input.json);
    }
    return inputs;
}

Input
readInput (const std::string& path)
{
    std::ifstream stream (path.c_str (), std::ios::binary);
    std::ostringstream content;
    content << stream.rdbuf ();

    Input input;
    input.name = path.substr (path.find_last_of ("/\\") + 1);
    input.json = content.str ();
    if (input.json.empty ())
    {
        fail ("cannot read " + path);
    }
    input.json16 = toUtf16 (input.json);
    return input;
}
