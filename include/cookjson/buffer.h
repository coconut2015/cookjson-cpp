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
#include <limits>
#include <new>

namespace cookjson
{

/**
 * A growable buffer that allocates from a cookmem memory context.  It grows
 * with reallocate (), which can often extend the memory in place.
 *
 * @tparam  MemCtx
 *          the cookmem memory context to allocate from.
 * @tparam  Char
 *          the character type.
 */
template<class MemCtx, class Char = char>
class Buffer
{
public:
    /**
     * Constructor.  No memory is allocated until it is needed.
     *
     * @param   memCtx
     *          the memory context, which must outlive this buffer.
     */
    explicit Buffer (MemCtx& memCtx)
    : m_memCtx (memCtx),
      m_data (nullptr),
      m_size (0),
      m_capacity (0)
    {
    }

    ~Buffer ()
    {
        if (m_data != nullptr)
        {
            m_memCtx.deallocate (toPointer (m_data));
        }
    }

    Buffer (const Buffer&) = delete;
    Buffer& operator= (const Buffer&) = delete;

    /** @return  the content, or nullptr if nothing was ever allocated. */
    Char* data () const { return m_data; }
    /** @return  the number of characters in the buffer. */
    std::size_t size () const { return m_size; }
    /** @return  whether the buffer is empty. */
    bool empty () const { return m_size == 0; }
    /** @return  the last character.  The buffer must not be empty. */
    Char back () const { return m_data[m_size - 1]; }
    /** Remove the last character.  The buffer must not be empty. */
    void pop () { --m_size; }
    /** Remove the content, but keep the memory. */
    void clear () { m_size = 0; }

    /**
     * Append a character.
     *
     * @param   ch
     *          the character to append.
     */
    void
    push (Char ch)
    {
        if (m_size == m_capacity)
        {
            grow (1);
        }
        m_data[m_size++] = ch;
    }

    /**
     * Append characters.
     *
     * @param   data
     *          the characters to append.  They must not be in this buffer.
     * @param   size
     *          the number of characters.
     */
    void
    append (const Char* data, std::size_t size)
    {
        if (size == 0)
        {
            return;
        }
        if (size > m_capacity - m_size)
        {
            grow (size);
        }
        std::memcpy (m_data + m_size, data, size * sizeof (Char));
        m_size += size;
    }

    /**
     * Make sure the buffer has at least the given capacity.
     *
     * @param   capacity
     *          the capacity in characters.
     * @throws  std::bad_alloc
     *          if the memory cannot be allocated.  The content is unchanged.
     */
    void
    reserve (std::size_t capacity)
    {
        if (capacity <= m_capacity)
        {
            return;
        }
        if (capacity > (std::numeric_limits<std::size_t>::max) () / sizeof (Char))
        {
            throw std::bad_alloc ();
        }
        const std::size_t bytes = capacity * sizeof (Char);
        void* ptr = m_data == nullptr
                    ? m_memCtx.allocate (bytes)
                    : m_memCtx.reallocate (toPointer (m_data), bytes);
        if (ptr == nullptr)
        {
            throw std::bad_alloc ();
        }
        m_data = static_cast<Char*> (ptr);
        m_capacity = capacity;
    }

private:
    typedef typename MemCtx::pointer pointer;

    static pointer
    toPointer (Char* data)
    {
        return static_cast<pointer> (static_cast<void*> (data));
    }

    void
    grow (std::size_t extra)
    {
        const std::size_t maxSize = (std::numeric_limits<std::size_t>::max) () / 2 / sizeof (Char);
        if (extra > maxSize - m_size)
        {
            throw std::bad_alloc ();
        }
        std::size_t capacity = m_capacity < 64 ? 64 : m_capacity;
        while (capacity < m_size + extra)
        {
            capacity *= 2;
        }
        reserve (capacity == m_capacity ? capacity * 2 : capacity);
    }

    MemCtx&         m_memCtx;
    Char*           m_data;
    std::size_t     m_size;
    std::size_t     m_capacity;
};

}   // namespace cookjson

#endif  // COOKJSON_BUFFER_H
