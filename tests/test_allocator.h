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
#ifndef COOKJSON_TEST_ALLOCATOR_H
#define COOKJSON_TEST_ALLOCATOR_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

// What the copies of a TestAllocator share.
struct Heap
{
    std::size_t count;  // the number of allocations that are not freed
    std::size_t bytes;  // their size
    std::size_t limit;  // the most bytes to give out
};

// An allocator with only what the standard requires, and without a default
// constructor or implicit conversions.
template<class T>
struct TestAllocator
{
    typedef T value_type;

    explicit TestAllocator (Heap& h) : heap (&h) {}
    // Some allocators need the size of the type.
    static const std::size_t VALUE_SIZE = sizeof (T);

    template<class U>
    explicit TestAllocator (const TestAllocator<U>& other) : heap (other.heap) {}

    T*
    allocate (std::size_t size)
    {
        if (size > (heap->limit - heap->bytes) / sizeof (T))
        {
            throw std::bad_alloc ();
        }
        T* ptr = std::allocator<T> ().allocate (size);
        ++heap->count;
        heap->bytes += size * sizeof (T);
        return ptr;
    }

    void
    deallocate (T* ptr, std::size_t size)
    {
        --heap->count;
        heap->bytes -= size * sizeof (T);
        std::allocator<T> ().deallocate (ptr, size);
    }

    Heap*   heap;
};

template<class T, class U>
inline bool
operator== (const TestAllocator<T>& a, const TestAllocator<U>& b)
{
    return a.heap == b.heap;
}

template<class T, class U>
inline bool
operator!= (const TestAllocator<T>& a, const TestAllocator<U>& b)
{
    return a.heap != b.heap;
}

// An allocator that cannot count more than 65535 items.
template<class T>
struct SmallAllocator
{
    typedef T               value_type;
    typedef std::uint16_t   size_type;

    SmallAllocator () {}
    template<class U>
    SmallAllocator (const SmallAllocator<U>&) {}

    T* allocate (size_type size) { return std::allocator<T> ().allocate (size); }
    void deallocate (T* ptr, size_type size) { std::allocator<T> ().deallocate (ptr, size); }

    template<class U>
    bool operator== (const SmallAllocator<U>&) const { return true; }
    template<class U>
    bool operator!= (const SmallAllocator<U>&) const { return false; }
};

#endif  // COOKJSON_TEST_ALLOCATOR_H
