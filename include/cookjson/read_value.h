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
#ifndef COOKJSON_READ_VALUE_H
#define COOKJSON_READ_VALUE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <utility>

#include "event.h"
#include "exception.h"
#include "reader.h"
#include "source.h"
#include "string.h"
#include "value.h"

namespace cookjson
{

/**
 * The default limit for arrays and objects inside of each other in a
 * JsonValue.  Destroying a value calls a function for each level, so very deep
 * ones need a lot of stack.
 *
 * @since   1.0
 */
const std::size_t DEFAULT_MAX_DEPTH = 1000;

/**
 * Builds values from the events of a reader.  Use readValue () instead.
 *
 * @tparam  Reader
 *          the type of the reader.
 */
template<class Reader>
class ValueReader
{
public:
    /** The type of the values. */
    typedef BasicJsonValue<typename Reader::char_type, typename Reader::allocator_type> Value;

    /** Constructor. */
    ValueReader (Reader& reader, std::size_t maxDepth)
    : m_reader (reader),
      m_allocator (reader.getAllocator ()),
      m_maxDepth (maxDepth),
      m_stack (nullptr),
      m_size (0),
      m_capacity (0)
    {
    }

    ValueReader (const ValueReader&) = delete;
    ValueReader& operator= (const ValueReader&) = delete;

    /** Destructor.  It frees the values that are left after an error. */
    ~ValueReader ()
    {
        for (std::size_t i = 0; i < m_size; ++i)
        {
            m_stack[i].destroy (m_allocator);
        }
        freeStack ();
    }

    /** Read the value that starts at an event. */
    Value
    read (Event event, std::size_t depth)
    {
        switch (event)
        {
            case Event::START_OBJECT:
            {
                checkDepth (depth);
                // The keys and values are on the stack until the end, so that
                // the object is allocated once, with the right size.
                const std::size_t start = m_size;
                while (m_reader.next () != Event::END_OBJECT)
                {
                    makeRoom (2);
                    push (Value (m_reader.getString (), m_allocator));
                    push (read (m_reader.next (), depth + 1));
                }
                Value value = Value::template createFrom<typename Value::Member> (
                    Value::KIND_OBJECT, m_stack + start, (m_size - start) / 2, m_allocator);
                m_size = start;
                return value;
            }
            case Event::START_ARRAY:
            {
                checkDepth (depth);
                const std::size_t start = m_size;
                for (Event next = m_reader.next (); next != Event::END_ARRAY; next = m_reader.next ())
                {
                    makeRoom (1);
                    push (read (next, depth + 1));
                }
                Value value = Value::template createFrom<Value> (Value::KIND_ARRAY, m_stack + start,
                                                                 m_size - start, m_allocator);
                m_size = start;
                return value;
            }
            case Event::VALUE_STRING:
                return Value (m_reader.getString (), m_allocator);
            case Event::VALUE_NUMBER:
                return readNumber ();
            case Event::VALUE_TRUE:
                return Value (true);
            case Event::VALUE_FALSE:
                return Value (false);
            case Event::VALUE_NULL:
                return Value ();
            default:
                throw JsonException (JsonError::STATE, "readValue () must be called at the start of a value",
                                     m_reader.getLocation ());
        }
    }

private:
    typedef typename std::allocator_traits<typename Reader::allocator_type>::template rebind_alloc<Value>
            StackAllocator;

    void
    checkDepth (std::size_t depth) const
    {
        if (depth >= m_maxDepth)
        {
            throw JsonException (JsonError::DEPTH, "there are too many levels of arrays and objects",
                                 m_reader.getLocation ());
        }
    }

    /**
     * Make room on the stack before a value is read, so that pushing it
     * cannot fail.  The values inside of it are pushed and removed again.
     */
    void
    makeRoom (std::size_t count)
    {
        if (m_capacity - m_size >= count)
        {
            return;
        }
        const std::size_t capacity = m_capacity < 16 ? 16 : m_capacity * 2;
        StackAllocator allocator (m_allocator);
        Value* const stack = cookjson::allocateItems (allocator, capacity);
        // The values are only moved as bytes.  The first time, there are none,
        // and copy_n () does nothing.
        std::copy_n (reinterpret_cast<const unsigned char*> (m_stack), m_size * sizeof (Value),
                     reinterpret_cast<unsigned char*> (stack));
        freeStack ();
        m_stack = stack;
        m_capacity = capacity;
    }

    void
    freeStack () noexcept
    {
        if (m_stack != nullptr)
        {
            StackAllocator allocator (m_allocator);
            typedef std::allocator_traits<StackAllocator> Traits;
            Traits::deallocate (allocator, m_stack, static_cast<typename Traits::size_type> (m_capacity));
        }
    }

    void
    push (Value&& value) noexcept
    {
        Value::relocate (m_stack + m_size, value);
        ++m_size;
    }

    Value
    readNumber () const
    {
        if (!m_reader.isIntegralNumber ())
        {
            return Value (m_reader.getDouble ());
        }

        const typename Reader::string_ref_type text = m_reader.getString ();
        const typename Reader::char_type* p = text.begin ();
        const bool negative = *p == '-';
        if (negative)
        {
            ++p;
        }
        const std::uint64_t limit = negative ? static_cast<std::uint64_t> (INT64_MAX) + 1 : UINT64_MAX;
        std::uint64_t number = 0;
        for (; p != text.end (); ++p)
        {
            const std::uint64_t digit = static_cast<std::uint64_t> (*p - '0');
            if (number > limit / 10 || digit > limit - number * 10)
            {
                return Value::createLargeInteger (m_reader.getDouble ());
            }
            number = number * 10 + digit;
        }
        if (!negative)
        {
            return Value (number);
        }
        if (number == 0)
        {
            return Value::createLargeInteger (-0.0);
        }
        // -number does not overflow when written this way.
        return Value (-static_cast<std::int64_t> (number - 1) - 1);
    }

    Reader&                             m_reader;
    typename Reader::allocator_type     m_allocator;
    std::size_t                         m_maxDepth;

    // The values, and the keys and values, of the arrays and objects that have
    // not ended.
    Value*                              m_stack;
    std::size_t                         m_size;
    std::size_t                         m_capacity;
};

/**
 * Read a value, with everything in it, from a reader.
 *
 * This reads the value that starts at the current event of the reader.  Before
 * the first event and at a key, it reads the value that follows.  Afterwards,
 * the reader is at the last event of the value.  It is therefore possible to
 * read only a part of a document this way, or one element of an array after
 * the other.
 *
 * The value uses the allocator of the reader.
 *
 * @tparam  Source
 *          the source of the reader.
 * @tparam  Allocator
 *          the allocator of the reader and the value.
 * @param   reader
 *          the reader.
 * @param   maxDepth
 *          the limit for arrays and objects inside of each other.
 * @return  the value.
 * @throws  JsonException
 *          if the input is not valid, with JsonError::DEPTH if there are more
 *          levels than maxDepth, or with JsonError::STATE if no value starts
 *          at the current event.
 * @since   1.0
 */
template<class Source, class Allocator>
BasicJsonValue<typename JsonReader<Source, Allocator>::char_type, Allocator>
readValue (JsonReader<Source, Allocator>& reader, std::size_t maxDepth = DEFAULT_MAX_DEPTH)
{
    Event event = reader.getEvent ();
    if (event == Event::NONE || event == Event::KEY_NAME)
    {
        event = reader.next ();
    }
    return ValueReader<JsonReader<Source, Allocator> > (reader, maxDepth).read (event, 0);
}

/**
 * Parse a UTF-8 document in memory.
 *
 * @param   json
 *          the document, which is not used after this returns.
 * @return  the root value.
 * @throws  JsonException
 *          if the input is not valid.
 * @since   1.0
 */
inline JsonValue
parseJson (const StringRef& json)
{
    MemorySource source (json);
    JsonReader<MemorySource> reader (source);
    JsonValue value = readValue (reader);
    reader.finish ();
    return value;
}

/**
 * Parse a UTF-16 document in memory.
 *
 * @param   json
 *          the document, which is not used after this returns.
 * @return  the root value.
 * @throws  JsonException
 *          if the input is not valid.
 * @since   1.0
 */
inline Utf16JsonValue
parseJson (const Utf16StringRef& json)
{
    Utf16MemorySource source (json);
    JsonReader<Utf16MemorySource> reader (source);
    Utf16JsonValue value = readValue (reader);
    reader.finish ();
    return value;
}

}   // namespace cookjson

#endif  // COOKJSON_READ_VALUE_H
