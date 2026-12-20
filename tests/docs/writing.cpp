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
#include <vector>

#include <cookjson.h>

using cookjson::JsonValue;

// [value]
void
changeValue ()
{
    JsonValue root = cookjson::parseJson ("{ \"name\": \"lamp\", \"price\": 12.5 }");
    root.getObject ().set ("price", 9.95);
    root.getObject ().set ("tags", JsonValue::createArray ());
    root["tags"].getArray ().push_back ("sale");

    std::cout << cookjson::toJson (root) << '\n';
    std::cout << cookjson::toJson (root, 2) << '\n';        // indented with 2 spaces
}
// [value end]

// [pieces]
struct Item
{
    std::string name;
    double      price;
    int         count;
};

void
writeItems (const std::vector<Item>& items)
{
    std::string json;
    cookjson::StringOutput output (json);
    cookjson::JsonWriter<cookjson::StringOutput> writer (output);

    writer.startObject ();
    writer.startArray ("items");
    for (const Item& item : items)
    {
        writer.startObject ();
        writer.write ("name", item.name);
        writer.write ("price", item.price);
        writer.write ("count", item.count);
        writer.endObject ();
    }
    writer.endArray ();
    writer.write ("next", nullptr);
    writer.endObject ();
    writer.finish ();

    std::cout << json << '\n';
}
// [pieces end]

// [raw]
void
writeResponse (const std::string& cached)
{
    std::string json;
    cookjson::StringOutput output (json);
    cookjson::JsonWriter<cookjson::StringOutput> writer (output);

    writer.startObject ();
    writer.write ("status", 200);
    writer.writeRaw ("data", cached);
    writer.endObject ();
    writer.finish ();

    std::cout << json << '\n';
}
// [raw end]

int
main ()
{
    changeValue ();
    writeItems ({ { "lamp", 12.5, 3 }, { "a \"big\" table", 100, 1 } });
    writeResponse ("[1,2,3]");
    return 0;
}
