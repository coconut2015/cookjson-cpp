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
#ifndef COOKJSON_UNITTEST_H
#define COOKJSON_UNITTEST_H

#include <cstdlib>
#include <iostream>

// Unlike assert (), these also work in release builds.
#define ASSERT_TRUE(cond) \
    do \
    { \
        if (!(cond)) \
        { \
            std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " << #cond << std::endl; \
            std::exit (1); \
        } \
    } while (0)

#define ASSERT_EQ(a, b) ASSERT_TRUE ((a) == (b))

#endif  // COOKJSON_UNITTEST_H
