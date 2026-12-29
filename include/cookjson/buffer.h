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
#include <memory>
#include <new>
#include <type_traits>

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

/** Throws std::bad_alloc if a number of items is more than one of the limits. */
inline void
checkItemCount (std::size_t count, std::size_t max, std::size_t allocatorMax)
{
    if (count > max || count > allocatorMax)
    {
        throw std::bad_alloc ();
    }
}

/**
 * Allocate memory for items, which are not constructed.
 *
 * @throws  std::bad_alloc
 *          also if the size does not fit in the size_type of the allocator,
 *          which can be smaller than std::size_t, or in std::ptrdiff_t.
 */
template<class Allocator>
inline typename std::allocator_traits<Allocator>::pointer
allocateItems (Allocator& allocator, std::size_t count)
{
    typedef std::allocator_traits<Allocator>    Traits;
    const std::size_t max = static_cast<std::size_t> ((std::numeric_limits<std::ptrdiff_t>::max) ()) /
                            sizeof (typename Traits::value_type);
    checkItemCount (count, max, Traits::max_size (allocator));
    return Traits::allocate (allocator, static_cast<typename Traits::size_type> (count));
}

/**
 * A block of memory for simple items, such as characters, which it does not
 * construct or destroy.  It is used in place of std::vector.
 */
template<class T, class Allocator>
class Block : private Allocator     // which takes no space if it is empty
{
    static_assert (std::is_trivially_copyable<T>::value && std::is_trivially_destructible<T>::value,
                   "Block is only for simple items");
    typedef std::allocator_traits<Allocator>    Traits;

public:
    /** Constructor for an empty block. */
    explicit Block (const Allocator& allocator) noexcept
    : Allocator (allocator),
      m_data (nullptr),
      m_size (0)
    {
    }

    /** Constructor for a block of a number of items, which are not set.  The number must not be 0. */
    Block (std::size_t size, const Allocator& allocator)
    : Allocator (allocator),
      m_data (nullptr),
      m_size (0)
    {
        resize (size, 0);
    }

    Block (const Block&) = delete;
    Block& operator = (const Block&) = delete;

    /** Destructor. */
    ~Block () { release (); }

    /** @return  the items. */
    T* data () noexcept { return m_data; }
    /** @return  the items. */
    const T* data () const noexcept { return m_data; }
    /** @return  the number of items. */
    std::size_t size () const noexcept { return m_size; }
    /** @return  a copy of the allocator. */
    Allocator getAllocator () const { return *this; }

    /**
     * Change the number of items.
     *
     * @param   size
     *          the new number of items, which must not be 0.
     * @param   keep
     *          the number of the first items to keep, which is at most both
     *          sizes.  The rest are not set.
     * @throws  std::bad_alloc
     *          if there is not enough memory, or if size is less than keep,
     *          since the caller made it too large for a std::size_t.
     */
    void
    resize (std::size_t size, std::size_t keep)
    {
        if (size < keep)
        {
            throw std::bad_alloc ();
        }
        T* const data = cookjson::allocateItems (static_cast<Allocator&> (*this), size);
        if (keep != 0)
        {
            std::memcpy (static_cast<void*> (data), static_cast<const void*> (m_data), keep * sizeof (T));
        }
        release ();
        m_data = data;
        m_size = size;
    }

private:
    void
    release () noexcept
    {
        if (m_data != nullptr)
        {
            Traits::deallocate (*this, m_data, static_cast<typename Traits::size_type> (m_size));
        }
    }

    T*          m_data;
    std::size_t m_size;
};

/**
 * A stack of simple items, which is used in place of std::vector.
 */
template<class T, class Allocator>
class Stack
{
public:
    /** Constructor. */
    explicit Stack (const Allocator& allocator) noexcept
    : m_block (allocator),
      m_end (nullptr),
      m_limit (nullptr)
    {
    }

    /** @return  the number of items. */
    std::size_t size () const noexcept { return static_cast<std::size_t> (m_end - m_block.data ()); }
    /** @return  the last item, which must exist. */
    const T& back () const noexcept { return m_end[-1]; }
    /** Remove the last item, which must exist. */
    void pop () noexcept { --m_end; }

    /** Add an item at the end. */
    void
    push (const T& item)
    {
        if (m_end == m_limit)
        {
            grow ();
        }
        *m_end++ = item;
    }

private:
    COOKJSON_NOINLINE void
    grow ()
    {
        const std::size_t size = this->size ();
        m_block.resize (size == 0 ? 16 : size * 2, size);
        m_end = m_block.data () + size;
        m_limit = m_block.data () + m_block.size ();
    }

    Block<T, Allocator> m_block;
    T*                  m_end;      // after the last item
    T*                  m_limit;    // the end of the block
};

/**
 * A buffer to assemble a string in.  Adding to it is inlined, unlike for
 * std::basic_string.
 */
template<class Char, class Allocator>
class Buffer
{
public:
    /** Constructor. */
    explicit Buffer (const Allocator& allocator) noexcept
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
    Allocator getAllocator () const { return m_storage.getAllocator (); }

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
        std::size_t size = m_storage.size () == 0 ? 64 : m_storage.size () * 2;
        if (size - m_size < extra)
        {
            size = m_size + extra;
        }
        m_storage.resize (size, m_size);
    }

    // All of its characters can be used, and m_size of them are.
    Block<Char, Allocator>  m_storage;
    std::size_t             m_size;
};

}   // namespace cookjson

#endif  // COOKJSON_BUFFER_H
