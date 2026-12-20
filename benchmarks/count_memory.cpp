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
 * Benchmark: count the memory
 *
 * This does not measure time.  It counts how often the parsers allocate
 * memory, and how much in total, to get every string and number of a UTF-8
 * document in memory.
 *
 *   cookjson     only copies strings that have escapes.  It also needs memory
 *                for deep nesting, and for some numbers.
 *   RapidJSON    copies every string to its stack, which grows as needed.
 *
 * Both have an allocator as a template parameter.  The ones here count.
 */
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>

#include <rapidjson/error/en.h>
#include <rapidjson/reader.h>

#include <cookjson.h>

#include "benchmark.h"

// This is not an anonymous namespace, since that makes the compiler inline
// more of RapidJSON, which then is up to 3 times slower with nested arrays.
namespace count_memory
{

static std::uint64_t allocationCount;
static std::uint64_t allocationBytes;

void*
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

// -- cookjson ---------------------------------------------------------------

// A standard allocator.
template<class T>
struct CookjsonAllocator
{
    typedef T value_type;

    CookjsonAllocator () {}
    template<class U>
    CookjsonAllocator (const CookjsonAllocator<U>&) {}

    T* allocate (std::size_t size) { return static_cast<T*> (countedAllocate (nullptr, size * sizeof (T))); }
    void deallocate (T* ptr, std::size_t) { std::free (ptr); }

    template<class U>
    bool operator== (const CookjsonAllocator<U>&) const { return true; }
    template<class U>
    bool operator!= (const CookjsonAllocator<U>&) const { return false; }
};

Result
cookjsonValues (const std::string& json)
{
    cookjson::MemorySource source (json.data (), json.size ());
    cookjson::JsonReader<cookjson::MemorySource, CookjsonAllocator<char> > reader (source);

    Result result;
    while (reader.hasNext ())
    {
        ++result.tokens;
        switch (reader.next ())
        {
            case cookjson::Event::KEY_NAME:
            case cookjson::Event::VALUE_STRING:
            {
                const auto text = reader.getString ();
                result.addText (text.data (), text.size ());
                break;
            }
            case cookjson::Event::VALUE_NUMBER:
                // Integers of up to 18 characters always fit in 64 bits.
                if (reader.isIntegralNumber () && reader.getString ().size () <= 18)
                {
                    result.sum += static_cast<double> (reader.getInt<std::int64_t> ());
                }
                else
                {
                    result.sum += reader.getDouble ();
                }
                break;
            default:
                break;
        }
    }
    reader.finish ();
    return result;
}

// -- RapidJSON --------------------------------------------------------------

// RapidJSON has its own kind of allocator.
struct RapidjsonAllocator
{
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

Result
rapidjsonValues (const std::string& json)
{
    rapidjson::StringStream stream (json.c_str ());
    RapidjsonAllocator allocator;
    rapidjson::GenericReader<rapidjson::UTF8<>, rapidjson::UTF8<>, RapidjsonAllocator> reader (&allocator);

    ValueHandler<rapidjson::UTF8<> > handler;
    reader.Parse<rapidjson::kParseFullPrecisionFlag> (stream, handler);
    if (reader.HasParseError ())
    {
        throw std::runtime_error (rapidjson::GetParseError_En (reader.GetParseErrorCode ()));
    }
    return handler.result;
}

// -- benchmark --------------------------------------------------------------

void
printAllocations (Result (*parse) (const std::string&), const std::string& json)
{
    allocationCount = 0;
    allocationBytes = 0;
    use (parse (json));
    std::cout << " | " << allocationCount << " (" << allocationBytes << " B)";
}

}   // namespace count_memory

void
countMemory (const std::vector<Input>& inputs)
{
    using namespace count_memory;

    std::cout << "\n## Memory\n\nAllocations to parse a UTF-8 document and get its values.\n\n"
              << "| Input | cookjson | RapidJSON |\n| --- | ---: | ---: |\n";
    for (const Input& input : inputs)
    {
        std::cout << "| " << input.name;
        printAllocations (cookjsonValues, input.json);
        printAllocations (rapidjsonValues, input.json);
        std::cout << " |\n";
    }
}
