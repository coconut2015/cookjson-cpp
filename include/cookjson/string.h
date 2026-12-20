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
#ifndef COOKJSON_STRING_H
#define COOKJSON_STRING_H

#include <cstddef>
#include <cstring>
#include <string>

#if __cplusplus >= 201703L || (defined (_MSVC_LANG) && _MSVC_LANG >= 201703L)
#define COOKJSON_HAS_STRING_VIEW 1
#include <string_view>
#else
#define COOKJSON_HAS_STRING_VIEW 0
#endif

namespace cookjson
{

/**
 * A reference to characters owned by something else.  It does not allocate
 * memory, and the characters are not NUL terminated.
 *
 * @tparam  Char
 *          the character type.
 */
template<class Char>
class BasicStringRef
{
public:
    /** Constructor for an empty string. */
    BasicStringRef ()
    : m_data (emptyString ()),
      m_size (0)
    {
    }

    /**
     * Constructor.
     *
     * @param   data
     *          the characters.
     * @param   size
     *          the number of characters.
     */
    BasicStringRef (const Char* data, std::size_t size)
    : m_data (data),
      m_size (size)
    {
    }

    /**
     * Constructor.
     *
     * @param   str
     *          a NUL terminated string.
     */
    BasicStringRef (const Char* str)
    : m_data (str),
      m_size (std::char_traits<Char>::length (str))
    {
    }

    /** This also rejects 0, such as an index for an object. */
    BasicStringRef (std::nullptr_t) = delete;

    /**
     * Constructor.
     *
     * @param   str
     *          a string, which must outlive this reference and not change.
     */
    template<class Traits, class Allocator>
    BasicStringRef (const std::basic_string<Char, Traits, Allocator>& str)
    : m_data (str.data ()),
      m_size (str.size ())
    {
    }

    /** @return  the characters, which are not NUL terminated. */
    const Char* data () const { return m_data; }
    /** @return  the number of characters. */
    std::size_t size () const { return m_size; }
    /** @return  whether the string is empty. */
    bool empty () const { return m_size == 0; }
    /** @return  the start of the characters. */
    const Char* begin () const { return m_data; }
    /** @return  the end of the characters. */
    const Char* end () const { return m_data + m_size; }

#if COOKJSON_HAS_STRING_VIEW
    /** Convert to a standard string view. */
    operator std::basic_string_view<Char> () const { return std::basic_string_view<Char> (m_data, m_size); }
#endif

    /** Compare the characters of two strings. */
    friend bool
    operator== (const BasicStringRef& a, const BasicStringRef& b)
    {
        // The data of empty strings can be nullptr, which memcmp () does not allow.
        return a.m_size == b.m_size &&
               (a.m_size == 0 || std::memcmp (a.m_data, b.m_data, a.m_size * sizeof (Char)) == 0);
    }

    /** Compare the characters of two strings. */
    friend bool
    operator!= (const BasicStringRef& a, const BasicStringRef& b)
    {
        return !(a == b);
    }

private:
    static const Char*
    emptyString ()
    {
        static const Char empty[1] = {};
        return empty;
    }

    const Char*     m_data;
    std::size_t     m_size;
};

/** A reference to UTF-8 characters. */
typedef BasicStringRef<char>        StringRef;
/** A reference to UTF-16 code units. */
typedef BasicStringRef<char16_t>    Utf16StringRef;

}   // namespace cookjson

#endif  // COOKJSON_STRING_H
