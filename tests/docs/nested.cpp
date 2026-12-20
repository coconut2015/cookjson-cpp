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

using cookjson::Event;

// [read]
struct Maker
{
    std::string name;
    std::string city;
};

struct Item
{
    std::string name;
    double      price = 0;
    Maker       maker;
};

// Each function starts after START_OBJECT, and returns at its END_OBJECT.
template<class Reader>
Maker
readMaker (Reader& reader)
{
    Maker maker;
    std::string key;
    while (reader.next () == Event::KEY_NAME)
    {
        reader.getString (key);
        reader.next ();     // move to the value
        if (key == "name")
        {
            reader.getString (maker.name);
        }
        else if (key == "city")
        {
            reader.getString (maker.city);
        }
        else
        {
            reader.skipValue ();
        }
    }
    return maker;
}

template<class Reader>
Item
readItem (Reader& reader)
{
    Item item;
    std::string key;
    while (reader.next () == Event::KEY_NAME)
    {
        reader.getString (key);
        reader.next ();     // move to the value
        if (key == "name")
        {
            reader.getString (item.name);
        }
        else if (key == "price")
        {
            item.price = reader.getDouble ();
        }
        else if (key == "maker" && reader.getEvent () == Event::START_OBJECT)
        {
            item.maker = readMaker (reader);
        }
        else
        {
            reader.skipValue ();
        }
    }
    return item;
}
// [read end]

// [main]
int
main ()
{
    const char* json =
        "[ { \"name\": \"lamp\", \"size\": { \"name\": \"small\", \"cm\": [ 10, 20 ] },"
        "    \"maker\": { \"name\": \"Acme\", \"city\": \"Oslo\" }, \"price\": 12.5 },"
        "  { \"name\": \"cup\", \"price\": 3, \"maker\": null } ]";

    cookjson::MemorySource source (json);
    cookjson::JsonReader<cookjson::MemorySource> reader (source);

    reader.next ();     // START_ARRAY
    while (reader.next () == Event::START_OBJECT)
    {
        const Item item = readItem (reader);
        std::cout << item.name << ", " << item.price << ", " << item.maker.name << '\n';
    }
    reader.finish ();
    return 0;
}
// [main end]
