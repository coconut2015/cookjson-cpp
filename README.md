# cookjson-cpp

[![CI](https://github.com/coconut2015/cookjson-cpp/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/coconut2015/cookjson-cpp/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/coconut2015/cookjson-cpp/branch/master/graph/badge.svg)](https://codecov.io/gh/coconut2015/cookjson-cpp)
[![C++11](https://img.shields.io/badge/C%2B%2B-11-blue)](CMakeLists.txt)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen)](include)
[![No dependencies](https://img.shields.io/badge/dependencies-none-brightgreen)](CMakeLists.txt)
[![UTF-8 and UTF-16](https://img.shields.io/badge/JSON-UTF--8%20%7C%20UTF--16-blue)](#utf-16)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache%202.0-blue)](LICENSE.txt)

A header-only C++11 pull parser and DOM for UTF-8 and UTF-16 JSON, with no dependencies.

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

Or read the whole document into memory:

```cpp
cookjson::JsonValue root = cookjson::parseJson ("{ \"items\": [ { \"id\": 12 } ] }");
int id = root["items"][0]["id"].getInt<int> ();
```

## Documentation

The [user guide](https://coconut2015.github.io/cookjson-cpp/) has a
[quick start](https://coconut2015.github.io/cookjson-cpp/getting-started/quick-start.html),
explains how to read [nested objects](https://coconut2015.github.io/cookjson-cpp/guide/nested.html),
[values in memory](https://coconut2015.github.io/cookjson-cpp/guide/dom.html)
and [files](https://coconut2015.github.io/cookjson-cpp/guide/sources.html), and lists all
[functions of the parser](https://coconut2015.github.io/cookjson-cpp/reference/parser.html).
Its source is in [docs_src/](docs_src).

AI tools can read it as text: [llms.txt](https://coconut2015.github.io/cookjson-cpp/llms.txt)
has a summary and a list of the pages, and
[llms-full.txt](https://coconut2015.github.io/cookjson-cpp/llms-full.txt) has everything in one
file.

## Motivation

This library exists because of the API and the design of
[RapidJSON](https://github.com/Tencent/rapidjson).  It is fast, but the speed comes with
an API that is hard to use.  With its streaming parser,

* **It calls you.**  The parser runs the loop and calls a handler for each token, so your
  code has to remember where it is in the document.
* **One number has five callbacks**: `Int`, `Uint`, `Int64`, `Uint64` and `Double`.  The
  input decides which one is called, so `2` and `2.5` arrive in different functions.
* **The pull mode still needs the handler.**  `IterativeParseNext ()` lets you run the
  loop, but passes the token to a callback instead of returning it.
* **Exact numbers are an option.**  By default, the last digits of a `double` can be
  wrong.  You have to know about `kParseFullPrecisionFlag`.
* **Errors are easy to miss.**  You have to check `HasParseError ()` after parsing.

Its DOM avoids the callbacks, but has the whole document in memory.  There, `a = b` moves
the value and leaves `b` null, and `GetInt ()` checks the type with an `assert`, which a
release build usually does not have.

For example, this reads the `name` and `price` of each item in an array:

<table>
<tr><th>cookjson-cpp</th><th>RapidJSON</th></tr>
<tr><td valign="top">

```cpp
template<class Parser>
Item
readItem (Parser& json)
{
    Item item;
    while (json.next () == Event::KEY_NAME)
    {
        std::string key;
        json.getString (key);
        json.next ();
        if (key == "name")
        {
            json.getString (item.name);
        }
        else if (key == "price")
        {
            item.price = json.getDouble ();
        }
    }
    return item;
}

// in the caller
while (json.next () == Event::START_OBJECT)
{
    items.push_back (readItem (json));
}
```

</td><td valign="top">

```cpp
struct ItemHandler
: BaseReaderHandler<UTF8<>, ItemHandler>
{
    std::vector<Item> items;
    std::string key;

    bool StartObject ()
    { items.push_back (Item ()); return true; }
    bool Key (const char* s, SizeType n, bool)
    { key.assign (s, n); return true; }
    bool String (const char* s, SizeType n, bool)
    {
        if (key == "name")
            items.back ().name.assign (s, n);
        return true;
    }
    bool Int (int n) { return set (n); }
    bool Uint (unsigned n) { return set (n); }
    bool Int64 (int64_t n) { return set (n); }
    bool Uint64 (uint64_t n) { return set (n); }
    bool Double (double n) { return set (n); }
    bool set (double n)
    {
        if (key == "price")
            items.back ().price = n;
        return true;
    }
};

// in the caller
reader.Parse<kParseFullPrecisionFlag> (
    stream, handler);
if (reader.HasParseError ()) { /* ... */ }
```

</td></tr>
</table>

With cookjson-cpp, your code asks for the next token.  A nested object is a function call,
and the state is in local variables.  A number is read as the type that you ask for,
always exactly, and every error is an exception with the line and column.

With the DOM of cookjson-cpp, `a = b` is a copy, and a wrong type is an exception.  It can
also read one part of a document at a time from the parser.

cookjson-cpp does not write JSON.  If you need that, RapidJSON does.

## Performance

You do not have to give up speed for this.  The chart compares getting every string and
number of a document, with exact numbers in both libraries.  Further right is faster, and
the scale is logarithmic.

[![Speed of cookjson-cpp and RapidJSON with UTF-8](benchmarks/utf8.svg)](benchmarks/README.md)

cookjson-cpp is faster than RapidJSON on 14 of the 18 documents, and faster than RapidJSON
with SIMD on 15.  It does not need SIMD instructions or compiler flags for this.

RapidJSON is faster with documents that are mostly brackets (*nested arrays*) or `true`,
`false` and `null` (*literals*), and about the same with short decimals and `\u` escapes.
Its default mode is also faster with decimals, but not exact.

The chart is from an Apple M6.  On x64, the number of documents on which cookjson-cpp is
faster is

| | RapidJSON | RapidJSON with SIMD |
| --- | ---: | ---: |
| GCC | 14 of 18 | 12 of 18 |
| MSVC | 14 of 18 | 13 of 18 |

There, RapidJSON with SIMD is faster with long strings.  See
[benchmarks](benchmarks/README.md) for UTF-16, files, all numbers, and how to run it on your
computer.

The DOM is a different picture: it is faster than that of RapidJSON on 8 of the 18 documents,
and on 4 if RapidJSON uses SIMD.  It usually needs less memory.

## Values in memory

`parseJson (text)` returns a `JsonValue`, and `readValue (parser)` reads the value at the
current event of any parser.

* A `JsonValue` is a normal C++ value: `=` copies, and `std::move ()` moves.
* `value["key"]` throws if the key is missing, and never adds it.  `value.find ("key")`
  returns `nullptr`.
* Arrays are a `std::vector`, and objects keep the order of their keys.
* `readValue ()` uses the allocator of the parser.

The [guide](https://coconut2015.github.io/cookjson-cpp/guide/dom.html) has examples.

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

The documentation is built with Doxygen, Sphinx and Python 3.13 or later:

```bash
pip install -r docs_src/requirements.txt
sphinx-build -W --keep-going -b html docs_src build/docs
```

Its examples are in `tests/docs/`, where the tests compare what they print with the
output that the documentation shows.
