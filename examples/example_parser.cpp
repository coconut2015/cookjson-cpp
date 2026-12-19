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
#include <vector>

#include <cookjson.h>

typedef cookmem::CachedMemContext<>     MemCtx;
typedef cookjson::String<MemCtx>        String;
typedef cookjson::StringAllocator<MemCtx>   StringAllocator;

struct Item
{
    explicit Item (MemCtx& memCtx)
    : name (StringAllocator (memCtx)),
      price (0)
    {
    }

    String  name;
    double  price;
};

// The caller drives the parser, so nested structures become nested calls.
template<class Parser>
Item
readItem (Parser& parser, MemCtx& memCtx)
{
    Item item (memCtx);
    while (parser.next () == cookjson::Event::KEY_NAME)
    {
        // getString () refers to the parser's memory, so compare it before
        // calling next ().
        const bool isName = parser.getString () == "name";
        const bool isPrice = parser.getString () == "price";
        parser.next ();
        if (isName)
        {
            parser.getString (item.name);
        }
        else if (isPrice)
        {
            item.price = parser.getDouble ();
        }
    }
    return item;
}

int
main ()
{
    const char* json = "[ { \"name\": \"caf\\u00e9\", \"price\": 3.5 },"
                       "  { \"name\": \"tea\", \"price\": 2 } ]";

    // Every allocation, including the strings, comes from this context.
    MemCtx memCtx;
    try
    {
        cookjson::MemorySource source (json);
        cookjson::JsonParser<cookjson::MemorySource, MemCtx> parser (memCtx, source);

        while (parser.hasNext ())
        {
            if (parser.next () == cookjson::Event::START_OBJECT)
            {
                const Item item = readItem (parser, memCtx);
                std::cout << item.name << ": " << item.price << std::endl;
            }
        }
        parser.finish ();
    }
    catch (const cookjson::JsonException& ex)
    {
        std::cerr << ex.what () << std::endl;
        return 1;
    }
    return 0;
}
