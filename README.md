# cookjson-cpp

[![CI](https://github.com/coconut2015/cookjson-cpp/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/coconut2015/cookjson-cpp/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/coconut2015/cookjson-cpp/branch/master/graph/badge.svg)](https://codecov.io/gh/coconut2015/cookjson-cpp)
[![C++11](https://img.shields.io/badge/C%2B%2B-11-blue)](CMakeLists.txt)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen)](include)
[![No dependencies](https://img.shields.io/badge/dependencies-none-brightgreen)](CMakeLists.txt)
[![UTF-8 and UTF-16](https://img.shields.io/badge/JSON-UTF--8%20%7C%20UTF--16-blue)](#utf-16)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache%202.0-blue)](LICENSE.txt)

A header-only C++11 library to read and write UTF-8 and UTF-16 JSON, with no
dependencies.  There are two ways to read a document.

**The DOM** reads it into memory as a tree of values:

```cpp
#include <cookjson.h>

cookjson::JsonValue root = cookjson::parseJson ("{ \"items\": [ { \"id\": 12 } ] }");
int id = root["items"][0]["id"].getInt<int> ();
```

**The pull parser**, `JsonReader`, gives your code one event after the other, and does not keep
the document:

```cpp
cookjson::MemorySource source ("{ \"id\": 12 }");
cookjson::JsonReader<cookjson::MemorySource> reader (source);

while (reader.hasNext ())
{
    if (reader.next () == cookjson::Event::VALUE_NUMBER)
    {
        int id = reader.getInt<int> ();
    }
}
reader.finish ();   // optional: check that nothing follows the root value
```

| | DOM | Pull parser |
| --- | --- | --- |
| Good for | values in any order, or to keep or change them | large documents, or to fill your own classes |
| Memory | the whole document | usually none, or a small buffer |
| Speed | fast | fastest |

You can use both together: the reader goes through a large file, and `readValue (reader)` reads
the parts that you want into memory.

[example_dom.cpp](examples/example_dom.cpp) and [example_reader.cpp](examples/example_reader.cpp)
read the same document in each way.

**Writing** works in both ways too: `toJson ()` writes a value from memory, and `JsonWriter`
writes piece by piece:

```cpp
std::string json = cookjson::toJson (root);

std::string list;
cookjson::StringOutput output (list);
cookjson::JsonWriter<cookjson::StringOutput> writer (output);
writer.startArray ();
writer.write (12);
writer.endArray ();
writer.finish ();
```

## Installation

Add the `include` directory to your include path, or use CMake:

```cmake
include (FetchContent)
FetchContent_Declare (cookjson-cpp
    GIT_REPOSITORY https://github.com/coconut2015/cookjson-cpp.git
    GIT_TAG        v1.0.0)
FetchContent_MakeAvailable (cookjson-cpp)

target_link_libraries (your_program PRIVATE cookjson::cookjson)
```

It can also be installed for `find_package (cookjson)`, see the
[installation](https://coconut2015.github.io/cookjson-cpp/getting-started/installation.html) page.

## Documentation

The [user guide](https://coconut2015.github.io/cookjson-cpp/) starts with a
[quick start](https://coconut2015.github.io/cookjson-cpp/getting-started/quick-start.html).
Its main pages are

* [values in memory](https://coconut2015.github.io/cookjson-cpp/guide/dom.html), the DOM
* [events](https://coconut2015.github.io/cookjson-cpp/guide/events.html) and
  [nested objects](https://coconut2015.github.io/cookjson-cpp/guide/nested.html) with the reader
* [writing JSON](https://coconut2015.github.io/cookjson-cpp/guide/writing.html)
* [files and other sources](https://coconut2015.github.io/cookjson-cpp/guide/sources.html)
* all functions of the [values](https://coconut2015.github.io/cookjson-cpp/reference/value.html),
  the [reader](https://coconut2015.github.io/cookjson-cpp/reference/reader.html) and the
  [writer](https://coconut2015.github.io/cookjson-cpp/reference/writer.html)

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

For example, this reads the `name` and `price` of each item in an array, with both parsers:

<table>
<tr><th>cookjson-cpp</th><th>RapidJSON</th></tr>
<tr><td valign="top">

```cpp
template<class Reader>
Item
readItem (Reader& json)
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
always exactly, and an error in the document is an exception with the line and column.

The DOM of RapidJSON needs no callbacks, but has surprises of its own:

| | cookjson-cpp | RapidJSON |
| --- | --- | --- |
| `a = b` | copies | moves, and `b` is then null |
| `GetInt ()` of `3000000000` or `2.5` | `getInt<int> ()` throws | an `assert`, and a wrong number in a release build |
| `value["key"]` without that key | throws | an `assert` |
| Adding a value | `array.push_back (1)` | `array.PushBack (1, document.GetAllocator ())` |
| The memory of a value | freed by the value with `std::allocator`, or all at once with a context of cookmem | freed all at once with its default allocator |
| Exact `double` | always | with `kParseFullPrecisionFlag` |

## Performance

### Pull parser

You do not have to give up speed for this.  The chart compares getting every string and
number of a document, with exact numbers in both libraries.  Further right is faster, and
the scale is logarithmic.

[![Speed of cookjson-cpp and RapidJSON with UTF-8](benchmarks/utf8.svg)](benchmarks/README.md)

cookjson-cpp is faster than RapidJSON on 14 of the 18 documents, and faster than RapidJSON
with SIMD on 16.  It does not need SIMD instructions or compiler flags for this.

RapidJSON is faster with documents that are mostly brackets (*nested arrays*) or `true`,
`false` and `null` (*literals*), and about the same with short decimals and `\u` escapes.
Its default mode is also faster with decimals, but not exact.

The chart is from an Apple M6.  On x64, the number of documents on which cookjson-cpp is
faster is

| | RapidJSON | RapidJSON with SIMD |
| --- | ---: | ---: |
| GCC | 15 of 18 | 13 of 18 |
| MSVC | 14 of 18 | 11 of 18 |

There, RapidJSON with SIMD is faster with long strings.  See
[benchmarks](benchmarks/README.md) for UTF-16, files, all numbers, and how to run it on your
computer.

### DOM

This is building the DOM, going through all values and freeing it, on the Apple M6.  The number
of documents on which cookjson-cpp is faster is

| | RapidJSON | RapidJSON with SIMD |
| --- | ---: | ---: |
| its default allocator | 12 of 18 | 5 of 18 |
| `CrtAllocator`, which can free single values | 14 of 18 | 12 of 18 |

Without SIMD in RapidJSON, cookjson-cpp is much faster with long strings, and about the same
with records.  RapidJSON is about 3 times as fast with small nested arrays, because its default
allocator never frees single values.  With a context of [cookmem](https://github.com/coconut2015/cookmem)
that is freed at once, cookjson-cpp is faster with records too, and half as fast with small nested
arrays.  cookjson-cpp needs less memory for most documents.

### Writer

Both writers get the same strings and numbers.

[![Speed of the writers of cookjson-cpp and RapidJSON with UTF-8](benchmarks/write-utf8.svg)](benchmarks/README.md)

The number of documents on which `JsonWriter` is faster is

| | RapidJSON | RapidJSON with SIMD |
| --- | ---: | ---: |
| Apple M6 | 16 of 18 | 15 of 18 |
| GCC, x64 | 17 of 18 | 13 of 18 |
| MSVC, x64 | 15 of 18 | 11 of 18 |

RapidJSON with SIMD is faster with long strings.  On x64, RapidJSON is faster with integers, and
with MSVC also with brackets and literals.

## Using the DOM

`parseJson (text)` reads a document in memory, and `readValue (reader)` reads the value at the
current event of a reader, so it works with files and streams too.

```cpp
JsonValue root = parseJson ("{ \"name\": \"lamp\", \"price\": 12.5 }");

if (root["price"].isInt<int> ())                // whether getInt<int> () works
{
    int price = root["price"].getInt<int> ();
}
if (const JsonValue* size = root.find ("size")) // nullptr if there is no such key
{
    double cm = size->getDouble ();
}

root.getObject ().set ("name", "cup");
root.getObject ().set ("tags", JsonValue::createArray ());
root["tags"].getArray ().push_back ("blue");
```

* A `JsonValue` is a normal C++ value: `=` copies everything in it, and `std::move ()` moves.
* `value["key"]` and `value[0]` throw if there is no such value, and never add one.
* `root.findPointer ("/items/0/id")` finds a value with a JSON Pointer (RFC 6901), or returns
  `nullptr`.  `setPointer ()` sets one and creates what is missing on the way, and
  `removePointer ()` removes one.
* `==` compares values with everything in them.  The order of the keys does not matter, except
  for those that are the same.
* Reading a value as the wrong type throws.  `getType ()`, `isString ()` and such tell the type.
* `getArray ()` and `getObject ()` return views with `size ()`, `[]`, `begin ()`,
  `push_back ()` and such.  Each array and object is one block of memory.  A `JsonObject` keeps
  the order of its keys, and compares them one by one to find one.
* As in RapidJSON, a value does not keep its allocator, so that it stays 16 bytes.  With
  `std::allocator` nothing changes.  With an allocator that has state, such as
  [cookmem](https://github.com/coconut2015/cookmem), functions that need memory take it as the
  last argument, and the memory is freed all at once.
* Integers that fit in 64 bits are exact, signed or not.  Other numbers are the closest `double`.
* At most 1000 arrays and objects can be inside of each other.  `readValue (reader, maxDepth)`
  changes this.

The [guide](https://coconut2015.github.io/cookjson-cpp/guide/dom.html) has more examples.

## Using the pull parser

`JsonReader<Source, Allocator>` has two template parameters:

* **Source** provides the input in chunks: `MemorySource` (not copied),
  `FileSource`, `StreamSource`, those for UTF-16, or any class with
  `bool read (const char*& begin, const char*& end)`.
  The source also decides the encoding, see [UTF-16](#utf-16).
* **Allocator** is any standard allocator, `std::allocator` by default.  Pass an
  allocator with state as the last constructor argument.  The sources for files and
  streams have the same parameter for their read buffer, so they are written
  `FileSource<>` with the default one.  `readValue ()` uses the allocator of the reader for the
  values.

`getString ()` of the reader returns a `StringRef` that is **only valid until the next call to
`next ()` or `finish ()`**.  To keep the text, copy it with `getString (str)`, where `str` is any
string type with `assign (const char*, size)`, such as `std::string`.  The text of a
`JsonValue` is valid for as long as the value is there and does not change.

## UTF-16

If the input is already UTF-16 in memory, pass it to `parseJson ()`, or use `Utf16MemorySource`
for the reader:

```cpp
cookjson::Utf16JsonValue root = cookjson::parseJson (u"{ \"id\": 12 }");

cookjson::Utf16MemorySource source (u"{ \"id\": 12 }");
cookjson::JsonReader<cookjson::Utf16MemorySource> reader (source);
```

Nothing is converted to UTF-8: `getString ()` returns a `Utf16StringRef`, and
`getString (str)` copies it to a `std::u16string`.  Columns and offsets are in
16-bit code units instead of bytes.

For files and streams, use `Utf16FileSource<>` and `Utf16StreamSource<>`.  They recognize both
byte orders, with or without a byte order mark.

`toJson ()` writes a `Utf16JsonValue` as a `std::u16string`, and `Utf16StringOutput`,
`Utf16FileOutput` and `Utf16StreamOutput` are for the writer.  `JsonWriter` can start with a byte
order mark.

`toUtf8 (text)` and `toUtf16 (text)` convert a string or a document to the other encoding.

For files in other encodings, `AutoSource<>` wraps a source of bytes, finds out if it is UTF-8 or
UTF-16, and in which byte order, and gives the reader UTF-8.  `EncodedOutput<>` writes any of
them.  UTF-32 is not supported, since it is not practical; if you need it, please
[raise an issue](https://github.com/coconut2015/cookjson-cpp/issues).

Your own UTF-16 sources need `typedef char16_t char_type;` and
`bool read (const char16_t*& begin, const char16_t*& end)`, with the code units in the byte
order of the machine.

## Behavior

* Any value can be the root, not only objects and arrays.
* Trailing commas, comments, `NaN`, `Infinity` and `\'` are errors, unless you allow them with
  `setAllowTrailingCommas (true)`, `setAllowComments (true)`, `setAllowNanAndInfinity (true)` or
  `setAllowEscapedApostrophe (true)` of the reader.
* `getInt<T> ()` throws if the number does not fit or is not an integer.  It
  does not truncate.
* The writer throws if a call would make the document invalid, or for infinity and NaN, unless
  you call `setWriteNanAndInfinity (true)`.  `setMaxDecimalPlaces (n)` rounds doubles, and
  `setEscapeNonAscii (true)` writes an ASCII document.
* If an object has the same key twice, the reader returns both.  The DOM also keeps both, and
  finds the last one.
* Every error is a `JsonException`.  Errors in the document have the line and column.
* `\u` escapes are converted to the encoding of the input, and unpaired surrogates
  in them are errors.
* Strings are only checked for valid UTF-8 or UTF-16 after `setValidateEncoding (true)` on the
  reader or the writer.

A reader or writer must be used from one thread at a time.  Several threads can read the same
`JsonValue` if none changes it.

## Build and test

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

The tests read the JSON files of the
[cookjson](https://github.com/coconut2015/cookjson) repository, which is expected
next to this directory.  Use `-DCOOKJSON_TEST_DATA=<path>` if its `tests/data` is
somewhere else.  One example of the documentation uses
[cookmem](https://github.com/coconut2015/cookmem), and is only built if that is next to this
directory too, or with `-DCOOKMEM_INCLUDE_DIR=<path>/include`.

The documentation is built with Doxygen, Sphinx and Python 3.13 or later:

```bash
pip install -r docs_src/requirements.txt
sphinx-build -W --keep-going -b html docs_src build/docs
```

Its examples are in `tests/docs/`, where the tests compare what they print with the
output that the documentation shows.
