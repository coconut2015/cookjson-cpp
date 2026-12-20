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

#include <cookjson.h>

void
check (const char* json)
{
    cookjson::MemorySource source (json);
    cookjson::JsonParser<cookjson::MemorySource> parser (source);
    try
    {
        while (parser.hasNext ())
        {
            parser.next ();
        }
        parser.finish ();
        std::cout << "valid\n";
    }
    catch (const cookjson::JsonException& ex)
    {
        const bool incomplete = ex.getError () == cookjson::JsonError::UNEXPECTED_EOF;
        std::cout << (incomplete ? "incomplete: " : "not valid: ") << ex.what () << '\n';
    }
}

int
main ()
{
    check ("[ 1, 2 ]");
    check ("[ 1,\n  2, ]");
    check ("[ 1, 2");
    check ("[ 1, 2 ] 3");
    return 0;
}
