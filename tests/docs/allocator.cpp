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
#include <memory_resource>

#include <cookjson.h>

int
main ()
{
    char buffer[1024];
    // With null_memory_resource (), using more than the buffer is an error.
    std::pmr::monotonic_buffer_resource memory (buffer, sizeof (buffer), std::pmr::null_memory_resource ());

    typedef std::pmr::polymorphic_allocator<char> Allocator;

    cookjson::MemorySource source ("[ \"a string with an escape \\n is copied\", { \"id\": 12 } ]");
    cookjson::JsonParser<cookjson::MemorySource, Allocator> parser (source, &memory);

    parser.next ();     // START_ARRAY
    parser.next ();     // VALUE_STRING
    std::cout << parser.getString ().size () << " characters\n";

    parser.next ();     // START_OBJECT
    const auto value = cookjson::readValue (parser);    // also in the buffer
    std::cout << "id " << value["id"].getInt<int> () << '\n';
    return 0;
}
