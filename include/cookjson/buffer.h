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
#ifndef COOKJSON_BUFFER_H
#define COOKJSON_BUFFER_H

#include <cstddef>
#include <cstring>
#include <vector>

// COOKJSON_INLINE is for the code of every event, which the compilers do not
// always inline.
#if defined (_MSC_VER)
#define COOKJSON_NOINLINE __declspec (noinline)
#define COOKJSON_INLINE __forceinline
#elif defined (__GNUC__)
#define COOKJSON_NOINLINE __attribute__ ((noinline))
#define COOKJSON_INLINE inline __attribute__ ((always_inline))
#else
#define COOKJSON_NOINLINE
#define COOKJSON_INLINE inline
#endif

namespace cookjson
{

/**
 * A buffer to assemble a string in.  Adding to it is inlined, unlike for
 * std::basic_string.
 */
template<class Char, class Allocator>
class Buffer
{
public:
    /** Constructor. */
    explicit Buffer (const Allocator& allocator)
    : m_storage (allocator),
      m_size (0)
    {
    }

    /** @return  the content. */
    const Char* data () const { return m_storage.data (); }
    /** @return  the number of characters. */
    std::size_t size () const { return m_size; }
    /** @return  whether the buffer is empty. */
    bool empty () const { return m_size == 0; }
    /** Remove the content, but keep the memory. */
    void clear () { m_size = 0; }
    /** @return  a copy of the allocator. */
    Allocator getAllocator () const { return m_storage.get_allocator (); }

    /**
     * Make space at the end of the buffer.
     *
     * @param   size
     *          the number of characters that are about to be added.
     * @return  where to write them.  Call add () afterwards.
     */
    Char*
    prepare (std::size_t size)
    {
        if (size > m_storage.size () - m_size)
        {
            grow (size);
        }
        return m_storage.data () + m_size;
    }

    /** Add the characters that were written after prepare (). */
    void add (std::size_t size) { m_size += size; }

    /** Append a character. */
    void
    push (Char ch)
    {
        *prepare (1) = ch;
        add (1);
    }

    /** Append characters, which must not be in this buffer. */
    void
    append (const Char* data, std::size_t size)
    {
        if (size != 0)
        {
            std::memcpy (prepare (size), data, size * sizeof (Char));
            add (size);
        }
    }

private:
    COOKJSON_NOINLINE void
    grow (std::size_t extra)
    {
        std::size_t size = m_storage.empty () ? 64 : m_storage.size () * 2;
        if (size - m_size < extra)
        {
            size = m_size + extra;
        }
        m_storage.resize (size);
    }

    // All of its characters can be used, and m_size of them are.
    std::vector<Char, Allocator>    m_storage;
    std::size_t                     m_size;
};

}   // namespace cookjson

#endif  // COOKJSON_BUFFER_H
