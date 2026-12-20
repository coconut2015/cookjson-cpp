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

// [skip]
/**
 * Skip the current value.  If it is an object or array, this moves to its end.
 */
template<class Parser>
void
skipValue (Parser& parser)
{
    const Event event = parser.getEvent ();
    if (event == Event::START_OBJECT || event == Event::START_ARRAY)
    {
        // The depth includes the object or array until its end event.
        const std::size_t depth = parser.getDepth ();
        while (parser.getDepth () >= depth)
        {
            parser.next ();
        }
    }
}
// [skip end]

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
template<class Parser>
Maker
readMaker (Parser& parser)
{
    Maker maker;
    std::string key;
    while (parser.next () == Event::KEY_NAME)
    {
        parser.getString (key);
        parser.next ();     // move to the value
        if (key == "name")
        {
            parser.getString (maker.name);
        }
        else if (key == "city")
        {
            parser.getString (maker.city);
        }
        else
        {
            skipValue (parser);
        }
    }
    return maker;
}

template<class Parser>
Item
readItem (Parser& parser)
{
    Item item;
    std::string key;
    while (parser.next () == Event::KEY_NAME)
    {
        parser.getString (key);
        parser.next ();     // move to the value
        if (key == "name")
        {
            parser.getString (item.name);
        }
        else if (key == "price")
        {
            item.price = parser.getDouble ();
        }
        else if (key == "maker" && parser.getEvent () == Event::START_OBJECT)
        {
            item.maker = readMaker (parser);
        }
        else
        {
            skipValue (parser);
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
    cookjson::JsonParser<cookjson::MemorySource> parser (source);

    parser.next ();     // START_ARRAY
    while (parser.next () == Event::START_OBJECT)
    {
        const Item item = readItem (parser);
        std::cout << item.name << ", " << item.price << ", " << item.maker.name << '\n';
    }
    parser.finish ();
    return 0;
}
// [main end]
