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

using cookjson::JsonValue;

// [read]
void
readValues ()
{
    const JsonValue root = cookjson::parseJson (
        "{ \"name\": \"lamp\", \"price\": 12.5, \"cm\": [ 10, 20 ], \"maker\": { \"city\": \"Oslo\" } }");

    std::string name;
    root["name"].getString (name);
    std::cout << name << ", " << root["price"].getDouble () << '\n';
    std::cout << root["maker"]["city"].getString ().size () << " characters\n";

    int sum = 0;
    for (const JsonValue& value : root["cm"].getArray ())
    {
        sum += value.getInt<int> ();
    }
    std::cout << "sum " << sum << '\n';

    for (const auto& member : root.getObject ())
    {
        const cookjson::StringRef key = member.getKey ();
        std::cout.write (key.data (), static_cast<std::streamsize> (key.size ()));
        std::cout << " is " << cookjson::getTypeName (member.getValue ().getType ()) << '\n';
    }

    // isInt () tells if getInt () works for a type.
    const JsonValue& price = root["price"];
    std::cout << "price is " << (price.isInt<int> () ? "an int" : "not an int") << '\n';

    // find () is for keys that can be missing.
    if (root.find ("color") == nullptr)
    {
        std::cout << "no color\n";
    }
}
// [read end]

// [change]
void
changeValues ()
{
    JsonValue root = JsonValue::createObject ();
    root.getObject ().set ("name", "cup");
    root.getObject ().set ("tags", JsonValue::createArray ());

    const cookjson::JsonArray tags = root["tags"].getArray ();
    tags.push_back ("blue");
    tags.push_back (3);

    JsonValue copy = root;      // has its own content
    copy["name"] = nullptr;
    copy.getObject ().remove ("tags");

    std::cout << root.size () << " and " << copy.size () << " members\n";
}
// [change end]

// [pointer]
void
findByPointer (const JsonValue& root, const std::string& pointer)
{
    if (const JsonValue* value = root.findPointer (pointer))
    {
        std::cout << pointer << ": " << cookjson::toJson (*value) << '\n';
    }
    else
    {
        std::cout << pointer << " is not there\n";
    }
}
// [pointer end]

// [edit]
void
editByPointer ()
{
    JsonValue config = cookjson::parseJson ("{ \"server\": { \"port\": 80 }, \"debug\": true }");

    config.setPointer ("/server/port", 8080);
    config.setPointer ("/server/hosts/-", "example.com");     // a new array
    config.removePointer ("/debug");

    std::cout << cookjson::toJson (config) << '\n';
}
// [edit end]

// [compare]
void
compareValues ()
{
    const JsonValue a = cookjson::parseJson ("{ \"id\": 2, \"tags\": [ \"blue\" ] }");
    const JsonValue b = cookjson::parseJson ("{ \"tags\": [ \"blue\" ], \"id\": 2.0 }");

    std::cout << (a == b ? "equal" : "different") << '\n';
    std::cout << (a["tags"][0] == "blue" ? "blue" : "not blue") << '\n';
}
// [compare end]

// [parts]
void
readParts ()
{
    cookjson::MemorySource source ("[ { \"id\": 1 }, { \"id\": 2 }, { \"id\": 3 } ]");
    cookjson::JsonReader<cookjson::MemorySource> reader (source);

    reader.next ();     // START_ARRAY
    while (reader.next () != cookjson::Event::END_ARRAY)
    {
        const JsonValue item = cookjson::readValue (reader);
        std::cout << "id " << item["id"].getInt<int> () << '\n';
    }
    reader.finish ();
}
// [parts end]

int
main ()
{
    readValues ();
    changeValues ();
    readParts ();

    const JsonValue root = cookjson::parseJson ("{ \"items\": [ { \"id\": 12, \"a/b\": true } ] }");
    findByPointer (root, "/items/0/id");
    findByPointer (root, "/items/0/a~1b");
    findByPointer (root, "/items/1/id");
    compareValues ();
    editByPointer ();
    return 0;
}
