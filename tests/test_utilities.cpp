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
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <string>

#include <cookjson.h>

#include "test_allocator.h"
#include "unittest.h"

using cookjson::JsonError;
using cookjson::JsonException;
using cookjson::StringRef;
using cookjson::toUtf16;
using cookjson::toUtf8;
using cookjson::Utf16StringRef;

// Check that a text is the same in both encodings.
static void
check (const std::string& utf8, const std::u16string& utf16)
{
    ASSERT_TRUE (toUtf16 (utf8) == utf16);
    ASSERT_EQ (toUtf8 (utf16), utf8);
}

// Whether converting fails with the right error
template<class Function>
static bool
isRejected (Function function)
{
    try
    {
        function ();
    }
    catch (const JsonException& ex)
    {
        return ex.getError () == JsonError::SYNTAX;
    }
    return false;
}

static void
testTexts ()
{
    check ("", u"");
    check ("text", u"text");
    check ("caf\xc3\xa9, \xe4\xb8\xad\xe6\x96\x87 \xf0\x9f\x98\x80!", u"caf\u00e9, \u4e2d\u6587 \U0001f600!");
    check (std::string ("a\0b", 3), std::u16string (u"a\0b", 3));
    check (std::string (5000, 'x') + "\xc3\xa9", std::u16string (5000, u'x') + u"\u00e9");

    // all that a StringRef accepts, also without a NUL at the end
    ASSERT_TRUE (toUtf16 ("ab") == u"ab");
    ASSERT_TRUE (toUtf16 (StringRef ("abc", 2)) == u"ab");
    ASSERT_EQ (toUtf8 (u"ab"), "ab");
    ASSERT_EQ (toUtf8 (Utf16StringRef (u"abc", 2)), "ab");
    ASSERT_TRUE (toUtf16 (StringRef ()).empty ());
    ASSERT_TRUE (toUtf8 (Utf16StringRef ()).empty ());
}

// Every code point, compared with the escapes that the reader reads
static void
testCodePoints ()
{
    static const char digits[] = "0123456789abcdef";
    for (std::uint32_t code = 0; code <= 0x10ffff; ++code)
    {
        if (code == 0xd800)
        {
            code = 0xe000;
        }
        std::u16string units;
        if (code < 0x10000)
        {
            units += static_cast<char16_t> (code);
        }
        else
        {
            units += static_cast<char16_t> (0xd800 + ((code - 0x10000) >> 10));
            units += static_cast<char16_t> (0xdc00 + ((code - 0x10000) & 0x3ff));
        }
        std::string json = "\"";
        for (char16_t unit : units)
        {
            json += "\\u";
            for (int shift = 12; shift >= 0; shift -= 4)
            {
                json += digits[(unit >> shift) & 15];
            }
        }
        json += '"';

        cookjson::MemorySource source (json);
        cookjson::JsonReader<cookjson::MemorySource> reader (source);
        reader.next ();
        std::string expected;
        reader.getString (expected);
        check (expected, units);
    }
}

static void
testInvalid ()
{
    for (const char* text : { "\x80", "a\xff", "\xc3", "\xc0\x80", "\xe4\xb8", "\xed\xa0\x80", "\xf4\x90\x80\x80" })
    {
        ASSERT_TRUE (isRejected ([&] { toUtf16 (text); }));
    }
    const char16_t high = 0xd83d;
    const char16_t low = 0xde00;
    for (const std::u16string& text : { std::u16string { high }, std::u16string { low }, std::u16string { high, u'a' },
                                        std::u16string { low, high } })
    {
        ASSERT_TRUE (isRejected ([&] { toUtf8 (text); }));
    }
}

static void
testDocument ()
{
    const std::string json = "{\"caf\xc3\xa9\":[\"\xf0\x9f\x98\x80\",1.5]}";
    const cookjson::Utf16JsonValue value = cookjson::parseJson (toUtf16 (json));
    ASSERT_TRUE (value[u"caf\u00e9"][0] == u"\U0001f600");
    ASSERT_EQ (toUtf8 (cookjson::toJson (value)), json);
}

// An allocator that must not be used, since the size is checked first.
struct UnusedAllocator
{
    typedef char value_type;

    char* allocate (std::size_t) { std::cerr << "allocated" << std::endl; std::exit (1); }
    void deallocate (char*, std::size_t) {}
    std::size_t max_size () const { return (std::numeric_limits<std::size_t>::max) (); }
};

// A size that is too large for a std::size_t must not become a small one.
static void
testBufferSize ()
{
    const std::string text = "a text that has to stay";
    cookjson::Buffer<char, std::allocator<char> > buffer ((std::allocator<char> ()));
    buffer.append (text.data (), text.size ());
    // These add up to 0, and to less than what is in the buffer.
    const std::size_t max = (std::numeric_limits<std::size_t>::max) ();
    for (const std::size_t extra : { max - text.size () + 1, max })
    {
        bool failed = false;
        try
        {
            buffer.prepare (extra);
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        ASSERT_TRUE (failed);
        ASSERT_EQ (std::string (buffer.data (), buffer.size ()), text);
    }
    buffer.append (text.data (), text.size ());
    ASSERT_EQ (std::string (buffer.data (), buffer.size ()), text + text);

    // Pointers in a larger block could not be subtracted.
    UnusedAllocator unused;
    bool rejected = false;
    try
    {
        cookjson::allocateItems (unused, max / 2 + 1);
    }
    catch (const std::bad_alloc&)
    {
        rejected = true;
    }
    ASSERT_TRUE (rejected);

    // The same for the size_type of the allocator, when the size is doubled.
    cookjson::Buffer<char, SmallAllocator<char> > small ((SmallAllocator<char> ()));
    cookjson::Stack<char, SmallAllocator<char> > stack ((SmallAllocator<char> ()));
    std::size_t failures = 0;
    try
    {
        for (int i = 0; i < 70000; ++i)
        {
            small.push ('a');
        }
    }
    catch (const std::bad_alloc&)
    {
        ++failures;
    }
    try
    {
        for (int i = 0; i < 70000; ++i)
        {
            stack.push ('b');
        }
    }
    catch (const std::bad_alloc&)
    {
        ++failures;
    }
    ASSERT_EQ (failures, 2u);
    ASSERT_EQ (std::string (small.data (), small.size ()), std::string (32768, 'a'));
    ASSERT_TRUE (stack.size () == 32768 && stack.back () == 'b');
}

int
main ()
{
    testTexts ();
    testCodePoints ();
    testInvalid ();
    testDocument ();
    testBufferSize ();
    std::cout << "All tests passed." << std::endl;
    return 0;
}
