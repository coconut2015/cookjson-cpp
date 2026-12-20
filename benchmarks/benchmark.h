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
#ifndef COOKJSON_BENCHMARK_H
#define COOKJSON_BENCHMARK_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

/*
 * What the benchmarks share: the documents, and measuring and printing.
 * Nothing here depends on a JSON parser.
 */

// -- documents --------------------------------------------------------------

struct Input
{
    std::string     name;
    std::string     json;
    std::u16string  json16;     // empty if json is not valid UTF-8
};

// Generate documents, which are the same each time.
std::vector<Input> makeInputs ();

// Read a file.
Input readInput (const std::string& path);

// -- results ----------------------------------------------------------------

// What a parser found.  All parsers have to find the same in a document.
// This also keeps the compiler from removing the work.
struct Result
{
    std::uint64_t   tokens;     // the number of tokens
    std::uint64_t   units;      // the total size of the strings
    std::uint64_t   check;      // some of the characters of the strings
    double          sum;        // the sum of the numbers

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

// -- measuring --------------------------------------------------------------

// Keep the compiler from removing the work.
void use (const Result& result);

// One way to parse or write a document.
struct Case
{
    std::string                             name;
    bool                                    exact;  // whether the numbers are exact
    std::function<Result (std::uint64_t)>   run;    // do it this many times
};

// The loop is in the function, so that its call does not matter.
template<class Function>
Case
makeCase (const std::string& name, bool exact, Function function)
{
    return Case { name, exact, [function] (std::uint64_t count)
    {
        Result result;
        for (std::uint64_t i = 0; i < count; ++i)
        {
            result = function ();
            use (result);
        }
        return result;
    } };
}

// A table of the speeds, with a row for each document.
class Table
{
public:
    explicit Table (const std::string& title);

    // Check that all cases have the same result, then measure and print them.
    void add (const std::string& input, std::size_t bytes, const std::vector<Case>& cases);

private:
    std::string m_title;
    bool        m_empty;
};

// The time of each sample.
extern double sampleSeconds;

// The largest difference between the median and the fastest sample.
extern double maxSpread;

// Print a message and exit.
[[noreturn]] void fail (const std::string& msg);

// -- benchmarks -------------------------------------------------------------

// Each is in the file with its name, and starts with a description.
void findTokens (const std::vector<Input>& inputs);     // find_tokens.cpp
void getValues (const std::vector<Input>& inputs);      // get_values.cpp
void readFiles (const std::vector<Input>& inputs);      // read_files.cpp
void buildDom (const std::vector<Input>& inputs);       // build_dom.cpp
void writeValues (const std::vector<Input>& inputs);    // write_values.cpp
void countMemory (const std::vector<Input>& inputs);    // count_memory.cpp

#endif  // COOKJSON_BENCHMARK_H
