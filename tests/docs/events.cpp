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
    cookjson::MemorySource source ("{ \"id\": 12, \"tags\": [ \"a\", null ] }");
    cookjson::JsonParser<cookjson::MemorySource> parser (source);

    while (parser.hasNext ())
    {
        const cookjson::Event event = parser.next ();
        std::cout << parser.getDepth () << ' ' << cookjson::getEventName (event) << '\n';
    }
    parser.finish ();
    return 0;
}
