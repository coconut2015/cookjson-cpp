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
#include <sstream>
#include <string>

#include <cookjson.h>

int
main ()
{
    // a UTF-16 file in big endian, with {"id": 7}
    const std::string bytes ("\0{\0\"\0i\0d\0\"\0:\0 \0007\0}", 18);
    std::istringstream stream (bytes);

    cookjson::StreamSource<> bytesSource (stream);
    cookjson::AutoSource<cookjson::StreamSource<> > source (bytesSource);
    cookjson::JsonReader<cookjson::AutoSource<cookjson::StreamSource<> > > reader (source);
    const cookjson::JsonValue root = cookjson::readValue (reader);

    std::cout << "id " << root["id"].getInt<int> () << '\n';
    std::cout << (source.getEncoding () == cookjson::Encoding::UTF16BE ? "UTF-16BE" : "other") << '\n';

    // Write the value as UTF-32, little endian.
    std::string utf32;
    cookjson::StringOutput bytesOutput (utf32);
    cookjson::EncodedOutput<cookjson::StringOutput> output (bytesOutput, cookjson::Encoding::UTF32LE);
    cookjson::JsonWriter<cookjson::EncodedOutput<cookjson::StringOutput> > writer (output);
    writer.write (root);
    writer.finish ();
    std::cout << utf32.size () << " bytes\n";
    return 0;
}
