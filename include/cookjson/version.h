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
#ifndef COOKJSON_VERSION_H
#define COOKJSON_VERSION_H

// CMakeLists.txt and the documentation read these three numbers, so each one
// has to stay on a line with "#define COOKJSON_VERSION_XXX number".

/**
 * The major version.  It changes if programs may have to be changed.
 *
 * @since   1.0
 */
#define COOKJSON_VERSION_MAJOR 1

/**
 * The minor version.  It changes for new features.
 *
 * @since   1.0
 */
#define COOKJSON_VERSION_MINOR 0

/**
 * The patch version.  It changes for fixes.
 *
 * @since   1.0
 */
#define COOKJSON_VERSION_PATCH 0

/**
 * The version as one number, to compare it.  It is 10203 for 1.2.3:
 *
 *     #if COOKJSON_VERSION >= 10203
 *
 * @since   1.0
 */
#define COOKJSON_VERSION \
    (COOKJSON_VERSION_MAJOR * 10000 + COOKJSON_VERSION_MINOR * 100 + COOKJSON_VERSION_PATCH)

#endif  // COOKJSON_VERSION_H
