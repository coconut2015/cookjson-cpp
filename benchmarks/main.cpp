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
 *     benchmark_rapidjson [-t milliseconds] [file.json ...]
 *
 * It uses generated documents and the given files.
 */
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iostream>

#include "benchmark.h"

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
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "-t") == 0 && i + 1 < argc)
        {
            sampleSeconds = std::atof (argv[++i]) / 1000;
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

    std::cout << "\nSpeeds are in MB of input per second.  Higher is better.\n";
    try
    {
        findTokens (inputs);
        getValues (inputs);
        readFiles (inputs);
        buildDom (inputs);
        countMemory (inputs);
    }
    catch (const std::exception& ex)
    {
        fail (ex.what ());
    }
    std::cout << "\nThe median sample was at most " << static_cast<int> (maxSpread * 100 + 0.5)
              << "% slower than the fastest one.\n";
    return 0;
}
