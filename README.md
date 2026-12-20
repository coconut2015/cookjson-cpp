# cookjson-cpp

[![CI](https://github.com/coconut2015/cookjson-cpp/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/coconut2015/cookjson-cpp/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/coconut2015/cookjson-cpp/branch/master/graph/badge.svg)](https://codecov.io/gh/coconut2015/cookjson-cpp)
[![C++11](https://img.shields.io/badge/C%2B%2B-11-blue)](CMakeLists.txt)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen)](include)
[![No dependencies](https://img.shields.io/badge/dependencies-none-brightgreen)](CMakeLists.txt)
[![UTF-8 and UTF-16](https://img.shields.io/badge/JSON-UTF--8%20%7C%20UTF--16-blue)](#utf-16)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache%202.0-blue)](LICENSE.txt)

A header-only C++11 pull parser for UTF-8 and UTF-16 JSON, with no dependencies.

```cpp
#include <cookjson.h>

cookjson::MemorySource source ("{ \"id\": 12 }");
cookjson::JsonParser<cookjson::MemorySource> parser (source);

while (parser.hasNext ())
{
    if (parser.next () == cookjson::Event::VALUE_NUMBER)
    {
        int id = parser.getInt<int> ();
    }
}
parser.finish ();   // optional: check that nothing follows the root value
```

See [example_parser.cpp](examples/example_parser.cpp) for nested objects.

## Template parameters

* **Source** provides the input in chunks: `MemorySource` (not copied),
  `FileSource`, `StreamSource`, or any class with
  `bool read (const char*& begin, const char*& end)`.
  The source also decides the encoding, see [UTF-16](#utf-16).
* **Allocator** is any standard allocator, `std::allocator` by default.  Pass an
  allocator with state as the last constructor argument.  `FileSource` and
  `StreamSource` have the same parameter for their read buffer, so they are written
  `FileSource<>` with the default one.

## Strings

`getString ()` returns a `StringRef` that is **only valid until the next call to
`next ()`**.  To keep the text, copy it with `getString (str)`, where `str` is any
string type with `assign (const char*, size)`, such as `std::string`.

## UTF-16

If the input is already UTF-16 in memory, parse it with `Utf16MemorySource`:

```cpp
cookjson::Utf16MemorySource source (u"{ \"id\": 12 }");
cookjson::JsonParser<cookjson::Utf16MemorySource> parser (source);
```

Nothing is converted to UTF-8: `getString ()` returns a `Utf16StringRef`, and
`getString (str)` copies it to a `std::u16string`.  Columns and offsets are in
16-bit code units instead of bytes.

Other UTF-16 sources need `typedef char16_t char_type;` and
`bool read (const char16_t*& begin, const char16_t*& end)`.  The code units must be in
the byte order of the machine.  `FileSource` and `StreamSource` only read UTF-8.

## Behavior

* Any value can be the root, not only objects and arrays.
* Trailing commas are errors.
* `getInt<T> ()` throws if the number does not fit or is not an integer.  It
  does not truncate.
* `\u` escapes are converted to the encoding of the input, and unpaired surrogates
  in them are errors.

Strings are not checked for valid UTF-8 or UTF-16.  A parser must be used from one
thread at a time.

## Build and test

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

The tests read the JSON files of the
[cookjson](https://github.com/coconut2015/cookjson) repository, which is expected
next to this directory.  Use `-DCOOKJSON_TEST_DATA=<path>` if its `tests/data` is
somewhere else.

See [benchmarks](benchmarks/README.md) for a comparison with RapidJSON.
