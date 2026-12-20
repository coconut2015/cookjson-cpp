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
 * Measures the cases of a benchmark.
 *
 * The result is the fastest of several samples.  The samples of the cases
 * take turns, so that a change in the speed of the machine affects all.
 */
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>

#include "benchmark.h"

static const int SAMPLES = 15;

double sampleSeconds = 0.004;
double maxSpread = 0;

static volatile std::uint64_t sink;

void
fail (const std::string& msg)
{
    std::cerr << msg << std::endl;
    std::exit (1);
}

void
use (const Result& result)
{
    sink = result.tokens + result.units + result.check + static_cast<std::uint64_t> (result.sum != 0);
}

static double
measure (const Case& item, std::uint64_t count)
{
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now ();
    item.run (count);
    return std::chrono::duration<double> (std::chrono::steady_clock::now () - start).count ();
}

// Find how often to run a case in each sample.
static std::uint64_t
findCount (const Case& item)
{
    std::uint64_t count = 1;
    double seconds = measure (item, count);
    while (seconds < sampleSeconds / 4)
    {
        count *= 2;
        seconds = measure (item, count);
    }
    return (std::max) (count, static_cast<std::uint64_t> (static_cast<double> (count) * sampleSeconds / seconds));
}

// Check that all cases agree with the first one.
static void
check (const std::string& input, const std::vector<Case>& cases)
{
    const Result expected = cases[0].run (1);
    for (const Case& item : cases)
    {
        const Result result = item.run (1);
        const double tolerance = item.exact ? 0 : std::fabs (expected.sum) * 1e-9;
        if (result.tokens != expected.tokens || result.units != expected.units || result.check != expected.check ||
            !(std::fabs (result.sum - expected.sum) <= tolerance))
        {
            fail (input + ": the result of " + item.name + " is different from " + cases[0].name);
        }
    }
}

Table::Table (const std::string& title)
: m_title (title),
  m_empty (true)
{
}

void
Table::add (const std::string& input, std::size_t bytes, const std::vector<Case>& cases)
{
    check (input, cases);

    std::vector<std::uint64_t> counts;
    for (const Case& item : cases)
    {
        counts.push_back (findCount (item));
    }
    std::vector<std::vector<double> > samples (cases.size ());
    for (int i = 0; i < SAMPLES; ++i)
    {
        for (std::size_t j = 0; j < cases.size (); ++j)
        {
            samples[j].push_back (measure (cases[j], counts[j]) / static_cast<double> (counts[j]));
        }
    }

    if (m_empty)
    {
        std::cout << "\n## " << m_title << "\n\n| Input |";
        for (const Case& item : cases)
        {
            std::cout << ' ' << item.name << " |";
        }
        std::cout << "\n| --- |";
        for (std::size_t j = 0; j < cases.size (); ++j)
        {
            std::cout << " ---: |";
        }
        std::cout << '\n';
        m_empty = false;
    }
    std::cout << "| " << input << " |";
    for (std::vector<double>& seconds : samples)
    {
        std::sort (seconds.begin (), seconds.end ());
        maxSpread = (std::max) (maxSpread, seconds[seconds.size () / 2] / seconds[0] - 1);
        std::cout << ' ' << static_cast<std::uint64_t> (static_cast<double> (bytes) / seconds[0] / 1e6 + 0.5) << " |";
    }
    std::cout << std::endl;
}
