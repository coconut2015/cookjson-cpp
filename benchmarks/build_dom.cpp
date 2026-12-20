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
 * Benchmark: build a DOM
 *
 * This parses a UTF-8 document in memory to a tree of values, and then goes
 * through the tree to get every string and number.  The time includes freeing
 * the tree.
 *
 *   cookjson                readValue () returns a JsonValue.  It uses
 *                           std::allocator for each array, object and long
 *                           string.
 *   RapidJSON exact         Document::Parse () with kParseFullPrecisionFlag,
 *                           so the numbers are exact as in cookjson.  Its
 *                           default allocator takes memory in large blocks,
 *                           and frees them all at once.
 *   RapidJSON exact, malloc is the same with an allocator that can free each
 *                           value, as std::allocator can.
 *
 * A second table has the memory that each tree uses.
 */
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <new>
#include <stdexcept>

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

#include <cookjson.h>

#include "benchmark.h"

// This is not an anonymous namespace, for the same reason as in the others.
namespace build_dom
{

// The bytes that are in use.  Each block starts with its size.
static std::size_t usedBytes;

union Header
{
    std::size_t     size;
    std::max_align_t align;
};

void*
countedAllocate (std::size_t size)
{
    Header* header = static_cast<Header*> (std::malloc (sizeof (Header) + size));
    if (header == nullptr)
    {
        throw std::bad_alloc ();
    }
    header->size = size;
    usedBytes += size;
    return header + 1;
}

void
countedFree (void* ptr)
{
    if (ptr != nullptr)
    {
        Header* header = static_cast<Header*> (ptr) - 1;
        usedBytes -= header->size;
        std::free (header);
    }
}

// -- cookjson ---------------------------------------------------------------

// A standard allocator that counts.
template<class T>
struct CookjsonAllocator
{
    typedef T value_type;

    CookjsonAllocator () {}
    template<class U>
    CookjsonAllocator (const CookjsonAllocator<U>&) {}

    T* allocate (std::size_t size) { return static_cast<T*> (countedAllocate (size * sizeof (T))); }
    void deallocate (T* ptr, std::size_t) { countedFree (ptr); }

    template<class U>
    bool operator== (const CookjsonAllocator<U>&) const { return true; }
    template<class U>
    bool operator!= (const CookjsonAllocator<U>&) const { return false; }
};

template<class Allocator>
cookjson::BasicJsonValue<char, Allocator>
cookjsonParse (const std::string& json)
{
    cookjson::MemorySource source (json);
    cookjson::JsonParser<cookjson::MemorySource, Allocator> parser (source);
    cookjson::BasicJsonValue<char, Allocator> value = cookjson::readValue (parser);
    parser.finish ();
    return value;
}

void
cookjsonVisit (const cookjson::JsonValue& value, Result& result)
{
    ++result.tokens;
    switch (value.getType ())
    {
        case cookjson::JsonType::OBJECT:
            for (const auto& member : value.getObject ())
            {
                const auto key = member.getKey ();
                ++result.tokens;
                result.addText (key.data (), key.size ());
                cookjsonVisit (member.getValue (), result);
            }
            ++result.tokens;
            break;
        case cookjson::JsonType::ARRAY:
            for (const auto& item : value.getArray ())
            {
                cookjsonVisit (item, result);
            }
            ++result.tokens;
            break;
        case cookjson::JsonType::STRING:
        {
            const auto text = value.getString ();
            result.addText (text.data (), text.size ());
            break;
        }
        case cookjson::JsonType::NUMBER:
            result.sum += value.getDouble ();
            break;
        default:
            break;
    }
}

Result
cookjsonDom (const std::string& json)
{
    const cookjson::JsonValue value = cookjsonParse<std::allocator<char> > (json);
    Result result;
    cookjsonVisit (value, result);
    return result;
}

std::size_t
cookjsonMemory (const std::string& json)
{
    const std::size_t before = usedBytes;
    const auto value = cookjsonParse<CookjsonAllocator<char> > (json);
    return usedBytes - before + sizeof (value);
}

// -- RapidJSON --------------------------------------------------------------

// RapidJSON has its own kind of allocator.
struct RapidjsonAllocator
{
    static const bool kNeedFree = true;

    void* Malloc (std::size_t size) { return size == 0 ? nullptr : countedAllocate (size); }

    void*
    Realloc (void* ptr, std::size_t oldSize, std::size_t size)
    {
        void* result = Malloc (size);
        if (ptr != nullptr && result != nullptr)
        {
            std::memcpy (result, ptr, oldSize < size ? oldSize : size);
        }
        countedFree (ptr);
        return result;
    }

    static void Free (void* ptr) { countedFree (ptr); }
};

template<class Document>
void
rapidjsonParse (const std::string& json, Document& document)
{
    document.template Parse<rapidjson::kParseFullPrecisionFlag> (json.c_str ());
    if (document.HasParseError ())
    {
        throw std::runtime_error (rapidjson::GetParseError_En (document.GetParseError ()));
    }
}

template<class Value>
void
rapidjsonVisit (const Value& value, Result& result)
{
    ++result.tokens;
    switch (value.GetType ())
    {
        case rapidjson::kObjectType:
            for (auto member = value.MemberBegin (); member != value.MemberEnd (); ++member)
            {
                ++result.tokens;
                result.addText (member->name.GetString (), member->name.GetStringLength ());
                rapidjsonVisit (member->value, result);
            }
            ++result.tokens;
            break;
        case rapidjson::kArrayType:
            for (auto item = value.Begin (); item != value.End (); ++item)
            {
                rapidjsonVisit (*item, result);
            }
            ++result.tokens;
            break;
        case rapidjson::kStringType:
            result.addText (value.GetString (), value.GetStringLength ());
            break;
        case rapidjson::kNumberType:
            result.sum += value.GetDouble ();
            break;
        default:
            break;
    }
}

template<class Document>
Result
rapidjsonDom (const std::string& json)
{
    Document document;
    rapidjsonParse (json, document);
    Result result;
    rapidjsonVisit (document, result);
    return result;
}

template<class Document>
std::size_t
rapidjsonMemory (const std::string& json)
{
    const std::size_t before = usedBytes;
    Document document;
    rapidjsonParse (json, document);
    return usedBytes - before + sizeof (typename Document::ValueType);
}

// -- benchmark --------------------------------------------------------------

typedef rapidjson::GenericDocument<rapidjson::UTF8<>, rapidjson::CrtAllocator> MallocDocument;
// The same two with an allocator that counts.
typedef rapidjson::GenericDocument<rapidjson::UTF8<>, rapidjson::MemoryPoolAllocator<RapidjsonAllocator> >
        CountedDocument;
typedef rapidjson::GenericDocument<rapidjson::UTF8<>, RapidjsonAllocator> CountedMallocDocument;

}   // namespace build_dom

void
buildDom (const std::vector<Input>& inputs)
{
    using namespace build_dom;

    Table table ("UTF-8, build a DOM");
    for (const Input& input : inputs)
    {
        const std::string& json = input.json;
        table.add (input.name, json.size (),
        {
            makeCase ("cookjson", true, [&] { return cookjsonDom (json); }),
            makeCase ("RapidJSON exact", true, [&] { return rapidjsonDom<rapidjson::Document> (json); }),
            makeCase ("RapidJSON exact, malloc", true, [&] { return rapidjsonDom<MallocDocument> (json); })
        });
    }

    std::cout << "\n## DOM memory\n\nBytes for each byte of UTF-8 input.  Lower is better.\n\n"
              << "| Input | cookjson | RapidJSON | RapidJSON, malloc |\n| --- | ---: | ---: | ---: |\n";
    for (const Input& input : inputs)
    {
        std::cout << "| " << input.name;
        for (std::size_t (*getMemory) (const std::string&) :
             { &cookjsonMemory, &rapidjsonMemory<CountedDocument>, &rapidjsonMemory<CountedMallocDocument> })
        {
            char text[32];
            std::snprintf (text, sizeof (text), " | %.1f",
                           static_cast<double> (getMemory (input.json)) / static_cast<double> (input.json.size ()));
            std::cout << text;
        }
        std::cout << " |\n";
    }
}
