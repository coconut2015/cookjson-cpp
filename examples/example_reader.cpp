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

struct Item
{
    std::string name;
    double      price;
};

// The caller drives the reader, so nested structures become nested calls.
template<class Reader>
Item
readItem (Reader& reader)
{
    Item item = { "", 0 };
    while (reader.next () == cookjson::Event::KEY_NAME)
    {
        // getString () refers to the reader's memory, so compare it before
        // calling next ().
        const bool isName = reader.getString () == "name";
        const bool isPrice = reader.getString () == "price";
        reader.next ();
        if (isName)
        {
            reader.getString (item.name);
        }
        else if (isPrice)
        {
            item.price = reader.getDouble ();
        }
        else
        {
            reader.skipValue ();
        }
    }
    return item;
}

int
main ()
{
    const char* json = "[ { \"name\": \"caf\\u00e9\", \"price\": 3.5 },"
                       "  { \"name\": \"tea\", \"price\": 2 } ]";

    try
    {
        cookjson::MemorySource source (json);
        cookjson::JsonReader<cookjson::MemorySource> reader (source);

        while (reader.hasNext ())
        {
            if (reader.next () == cookjson::Event::START_OBJECT)
            {
                const Item item = readItem (reader);
                std::cout << item.name << ": " << item.price << std::endl;
            }
        }
        reader.finish ();
    }
    catch (const cookjson::JsonException& ex)
    {
        std::cerr << ex.what () << std::endl;
        return 1;
    }
    return 0;
}
