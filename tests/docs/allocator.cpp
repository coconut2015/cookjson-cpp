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
#include <iostream>
#include <new>
#include <string>

#include <cookjson.h>
#include <cookmem.h>

// [release]
typedef cookmem::CachedMemContext<> Memory;
typedef cookmem::Allocator<char> Allocator;
typedef cookjson::BasicJsonValue<char, Allocator> Value;

// Read a document into memory of the context.
Value*
parse (Memory& memory, const std::string& json)
{
    cookjson::MemorySource source (json);
    cookjson::JsonParser<cookjson::MemorySource, Allocator> parser (source, Allocator (memory));

    Value* root = memory.create<Value> (cookjson::readValue (parser));
    parser.finish ();
    return root;
}

void
handleRequests ()
{
    Memory memory;
    for (int id = 1; id <= 3; ++id)
    {
        const Value& root = *parse (memory, "{ \"id\": " + std::to_string (id) + ", \"tags\": [ \"a\", \"b\" ] }");
        std::cout << "id " << root["id"].getInt<int> () << ", " << root["tags"].size () << " tags\n";

        memory.releaseAll ();   // root and everything in it, at once
    }
}
// [release end]

// [limit]
void
limitMemory ()
{
    Memory memory;
    memory.setFootprintLimit (1024 * 1024);

    const std::string large = "[ \"" + std::string (2000000, 'x') + "\" ]";
    try
    {
        parse (memory, large);
    }
    catch (const std::bad_alloc&)
    {
        std::cout << "the document needs too much memory\n";
    }
}
// [limit end]

// [buffer]
void
useBuffer ()
{
    typedef cookmem::MemContext<cookmem::FixedArena, cookmem::NoActionMemLogger> FixedMemory;
    typedef cookmem::Allocator<char, cookmem::MemContextProvider<FixedMemory> > FixedAllocator;

    char buffer[16384];
    cookmem::FixedArena arena (buffer, sizeof (buffer));
    cookmem::NoActionMemLogger logger;
    FixedMemory memory (arena, logger);

    cookjson::MemorySource source ("[ \"a string with an escape \\n is copied\" ]");
    cookjson::JsonParser<cookjson::MemorySource, FixedAllocator> parser (source, FixedAllocator (memory));

    parser.next ();     // START_ARRAY
    parser.next ();     // VALUE_STRING
    std::cout << parser.getString ().size () << " characters\n";
}
// [buffer end]

int
main ()
{
    handleRequests ();
    limitMemory ();
    useBuffer ();
    return 0;
}
