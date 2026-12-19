# cookjson-cpp

A header-only C++11 pull parser for UTF-8 JSON.  It follows the
`javax.json.stream.JsonParser` design of CookJson, and allocates all its memory
from a [cookmem](https://github.com/coconut2015/cookmem) memory context.

```cpp
#include <cookjson.h>

typedef cookmem::CachedMemContext<> MemCtx;

MemCtx memCtx;
cookjson::MemorySource source ("{ \"id\": 12 }");
cookjson::JsonParser<cookjson::MemorySource, MemCtx> parser (memCtx, source);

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
* **MemCtx** is any cookmem memory context, including one over a `FixedArena`.

## Strings

`getString ()` returns a `StringRef` that is **only valid until the next call to
`next ()`**.  To keep the text, copy it with `getString (str)`, where `str` is any
string type with `assign (const char*, size)`.  `cookjson::String<MemCtx>` is a
string that allocates from the memory context.

## Differences from the Java parser

* Any value can be the root, not only objects and arrays.
* Trailing commas are errors.
* `getInt<T> ()` throws if the number does not fit or is not an integer, instead
  of truncating.
* `\u` escapes are converted to UTF-8, and unpaired surrogates are errors.

Bytes in strings are not checked for valid UTF-8.  A parser and its memory context
must be used from one thread at a time.

## Build and test

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

CMake uses an installed cookmem if it finds one, and downloads it otherwise.

The tests read the JSON files of the
[cookjson](https://github.com/coconut2015/cookjson) repository, which is expected
next to this directory.  Use `-DCOOKJSON_TEST_DATA=<path>` if its `tests/data` is
somewhere else.
