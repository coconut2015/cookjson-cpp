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
 * Compares the speed of cookjson-cpp and RapidJSON.
 *
 *     benchmark_rapidjson [-t milliseconds] [-b benchmark] [file.json ...]
 *
 * It uses generated documents and the given files.  -b runs only one benchmark,
 * such as -b writeValues.
 */
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iostream>

#include "benchmark.h"

struct Benchmark
{
    const char* name;
    void (*run) (const std::vector<Input>&);
};

static const Benchmark BENCHMARKS[] =
{
    { "findTokens", findTokens },
    { "getValues", getValues },
    { "readFiles", readFiles },
    { "buildDom", buildDom },
    { "writeValues", writeValues },
    { "countMemory", countMemory }
};

int
main (int argc, const char* argv[])
{
#ifndef NDEBUG
    std::cout << "This is not a release build, so the results do not mean much.\n\n";
#endif
#if defined (RAPIDJSON_NEON)
    std::cout << "SIMD in RapidJSON: NEON\n";
#elif defined (RAPIDJSON_SSE42)
    std::cout << "SIMD in RapidJSON: SSE4.2\n";
#else
    std::cout << "SIMD in RapidJSON: off\n";
#endif

    std::vector<Input> inputs = makeInputs ();
    std::string only;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "-t") == 0 && i + 1 < argc)
        {
            sampleSeconds = std::atof (argv[++i]) / 1000;
        }
        else if (std::strcmp (argv[i], "-b") == 0 && i + 1 < argc)
        {
            only = argv[++i];
        }
        else
        {
            inputs.push_back (readInput (argv[i]));
        }
    }
    if (!(sampleSeconds > 0))
    {
        fail ("the time must be positive");
    }

    std::cout << "\nSpeeds are in MB of JSON per second.  Higher is better.\n";
    try
    {
        bool found = false;
        for (const Benchmark& benchmark : BENCHMARKS)
        {
            if (only.empty () || only == benchmark.name)
            {
                benchmark.run (inputs);
                found = true;
            }
        }
        if (!found)
        {
            fail ("there is no benchmark " + only);
        }
    }
    catch (const std::exception& ex)
    {
        fail (ex.what ());
    }
    std::cout << "\nThe median sample was at most " << static_cast<int> (maxSpread * 100 + 0.5)
              << "% slower than the fastest one.\n";
    return 0;
}
