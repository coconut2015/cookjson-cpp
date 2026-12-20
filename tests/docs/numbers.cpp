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

int
main ()
{
    cookjson::MemorySource source ("[ 200, -1, 2.0, 12345678901234567890123 ]");
    cookjson::JsonParser<cookjson::MemorySource> parser (source);

    parser.next ();     // START_ARRAY
    while (parser.next () == cookjson::Event::VALUE_NUMBER)
    {
        std::cout << parser.getString ().size () << " characters, " << parser.getDouble ();
        try
        {
            const unsigned char value = parser.getInt<unsigned char> ();
            std::cout << ", fits: " << static_cast<int> (value) << '\n';
        }
        catch (const cookjson::JsonException& ex)
        {
            std::cout << ", " << ex.what () << '\n';
        }
    }
    parser.finish ();
    return 0;
}
