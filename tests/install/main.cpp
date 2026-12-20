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

// The argument is the version of the package.
int
main (int argc, const char* argv[])
{
    const std::string version = std::to_string (COOKJSON_VERSION_MAJOR) + "." +
                                std::to_string (COOKJSON_VERSION_MINOR) + "." +
                                std::to_string (COOKJSON_VERSION_PATCH);
    if (argc != 2 || version != argv[1])
    {
        std::cerr << "The headers have version " << version << std::endl;
        return 1;
    }
    return cookjson::parseJson ("[12]")[0].getInt<int> () == 12 ? 0 : 1;
}
