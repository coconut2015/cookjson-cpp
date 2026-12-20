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
#ifndef COOKJSON_READER_H
#define COOKJSON_READER_H

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include "event.h"
#include "exception.h"
#include "parser.h"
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
 * Builds values from the events of a parser.  Use readValue () instead.
 *
 * @tparam  Parser
 *          the type of the parser.
 */
template<class Parser>
class ValueReader
{
public:
    /** The type of the values. */
    typedef BasicJsonValue<typename Parser::char_type, typename Parser::allocator_type> Value;

    /** Constructor. */
    ValueReader (Parser& parser, std::size_t maxDepth)
    : m_parser (parser),
      m_allocator (parser.getAllocator ()),
      m_maxDepth (maxDepth),
      m_values (typename Value::Array::allocator_type (m_allocator)),
      m_members (MemberAllocator (m_allocator))
    {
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
                const std::size_t start = m_members.size ();
                if (m_members.capacity () == 0)
                {
                    m_members.reserve (16);
                }
                while (m_parser.next () != Event::END_OBJECT)
                {
                    m_members.push_back (Member (m_parser.getString (), Value (), m_allocator));
                    // This changes m_members, so it has to be done first.
                    Value member = read (m_parser.next (), depth + 1);
                    m_members.back ().getValue () = std::move (member);
                }

                Value value = Value::createObject (m_allocator);
                if (m_members.size () != start)
                {
                    const auto first = m_members.begin () + static_cast<std::ptrdiff_t> (start);
                    value.getObject ().addAll (std::make_move_iterator (first),
                                               std::make_move_iterator (m_members.end ()));
                    m_members.erase (first, m_members.end ());
                }
                return value;
            }
            case Event::START_ARRAY:
            {
                checkDepth (depth);
                const std::size_t start = m_values.size ();
                if (m_values.capacity () == 0)
                {
                    m_values.reserve (16);
                }
                for (Event next = m_parser.next (); next != Event::END_ARRAY; next = m_parser.next ())
                {
                    m_values.push_back (read (next, depth + 1));
                }

                Value value = Value::createArray (m_allocator);
                if (m_values.size () != start)
                {
                    const auto first = m_values.begin () + static_cast<std::ptrdiff_t> (start);
                    value.getArray ().assign (std::make_move_iterator (first),
                                              std::make_move_iterator (m_values.end ()));
                    m_values.erase (first, m_values.end ());
                }
                return value;
            }
            case Event::VALUE_STRING:
                return Value (m_parser.getString (), m_allocator);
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
                                     m_parser.getLocation ());
        }
    }

private:
    typedef BasicJsonMember<typename Parser::char_type, typename Parser::allocator_type>    Member;
    typedef typename std::allocator_traits<typename Parser::allocator_type>::template rebind_alloc<Member>
            MemberAllocator;

    void
    checkDepth (std::size_t depth) const
    {
        if (depth >= m_maxDepth)
        {
            throw JsonException (JsonError::DEPTH, "there are too many levels of arrays and objects",
                                 m_parser.getLocation ());
        }
    }

    Value
    readNumber () const
    {
        if (!m_parser.isIntegralNumber ())
        {
            return Value (m_parser.getDouble ());
        }

        const typename Parser::string_ref_type text = m_parser.getString ();
        const typename Parser::char_type* p = text.begin ();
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
                return Value::createLargeInteger (m_parser.getDouble ());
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

    Parser&                             m_parser;
    typename Parser::allocator_type     m_allocator;
    std::size_t                         m_maxDepth;

    // The values and members of the arrays and objects that have not ended.
    // Each array and object is then allocated once, with the right size.
    typename Value::Array                   m_values;
    std::vector<Member, MemberAllocator>    m_members;
};

/**
 * Read a value, with everything in it, from a parser.
 *
 * This reads the value that starts at the current event of the parser.  Before
 * the first event and at a key, it reads the value that follows.  Afterwards,
 * the parser is at the last event of the value.  It is therefore possible to
 * read only a part of a document this way, or one element of an array after
 * the other.
 *
 * The value uses the allocator of the parser.
 *
 * @tparam  Source
 *          the source of the parser.
 * @tparam  Allocator
 *          the allocator of the parser and the value.
 * @param   parser
 *          the parser.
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
BasicJsonValue<typename JsonParser<Source, Allocator>::char_type, Allocator>
readValue (JsonParser<Source, Allocator>& parser, std::size_t maxDepth = DEFAULT_MAX_DEPTH)
{
    Event event = parser.getEvent ();
    if (event == Event::NONE || event == Event::KEY_NAME)
    {
        event = parser.next ();
    }
    return ValueReader<JsonParser<Source, Allocator> > (parser, maxDepth).read (event, 0);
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
    JsonParser<MemorySource> parser (source);
    JsonValue value = readValue (parser);
    parser.finish ();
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
    JsonParser<Utf16MemorySource> parser (source);
    Utf16JsonValue value = readValue (parser);
    parser.finish ();
    return value;
}

}   // namespace cookjson

#endif  // COOKJSON_READER_H
