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
#include <string>

#include <cookjson.h>

int
main ()
{
    const std::u16string json = u"{ \"caf\\u00e9\": 2.5 }";
    cookjson::Utf16MemorySource source (json.data (), json.size ());
    cookjson::JsonReader<cookjson::Utf16MemorySource> reader (source);

    reader.next ();     // START_OBJECT
    reader.next ();     // KEY_NAME
    std::u16string key;
    reader.getString (key);
    reader.next ();     // VALUE_NUMBER
    std::cout << key.size () << " code units, " << reader.getDouble () << '\n';
    return 0;
}
