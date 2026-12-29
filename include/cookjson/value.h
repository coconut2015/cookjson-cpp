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
#ifndef COOKJSON_VALUE_H
#define COOKJSON_VALUE_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

#include "buffer.h"
#include "exception.h"
#include "string.h"

namespace cookjson
{

/**
 * The type of a JsonValue.
 *
 * @since   1.0
 */
enum class JsonType
{
    NULL_VALUE,     ///< null
    BOOLEAN,        ///< true or false
    NUMBER,         ///< a number
    STRING,         ///< a string
    ARRAY,          ///< an array
    OBJECT          ///< an object
};

/**
 * Get the name of a type.
 *
 * @param   type
 *          the type.
 * @return  the name of the type in messages, such as "an object".
 * @since   1.0
 */
inline const char*
getTypeName (JsonType type)
{
    switch (type)
    {
        case JsonType::NULL_VALUE:  return "null";
        case JsonType::BOOLEAN:     return "a boolean";
        case JsonType::NUMBER:      return "a number";
        case JsonType::STRING:      return "a string";
        case JsonType::ARRAY:       return "an array";
        case JsonType::OBJECT:      return "an object";
    }
    return "unknown";
}

/**
 * Whether a type is for integers, and not for characters or booleans.
 */
template<class T>
struct IsJsonInteger
{
    /** The result. */
    static const bool value = std::is_integral<T>::value && !std::is_same<T, bool>::value &&
                              !std::is_same<T, char>::value && !std::is_same<T, wchar_t>::value &&
#ifdef __cpp_char8_t
                              !std::is_same<T, char8_t>::value &&
#endif
                              !std::is_same<T, char16_t>::value && !std::is_same<T, char32_t>::value;
};

template<class Char, class Allocator>
class BasicJsonMember;

template<class Value>
class BasicJsonArray;

template<class Value>
class BasicJsonObject;

template<class Output, class Allocator>
class JsonWriter;

template<class Reader>
class ValueReader;

/**
 * A JSON value in memory: null, a boolean, a number, a string, an array or an
 * object.
 *
 * A value is 16 bytes.  A long string, and the values of an array or object,
 * are each in one block of memory.  An empty array or object has none.
 *
 * As in RapidJSON, a value does not keep its allocator.  Functions that need
 * memory, such as BasicJsonArray::push_back (), take it as an argument, which
 * is Allocator () by default.  The memory of a value must always come from the
 * same allocator, and moving a value only moves the pointer to it.
 *
 * An allocator without state, such as std::allocator, can be created again to
 * free the memory, so the value is then a normal value: it frees its memory
 * when it is destroyed, and it can be copied.  FREES_MEMORY tells which kind
 * the allocator is.  Otherwise, as with the memory contexts of cookmem, a
 * value frees nothing by itself.  Its memory is freed with that of the
 * allocator, or by destroy ().  Such a value is copied with the constructor
 * that takes the allocator.
 *
 * Functions that do not fit the type, such as getInt () of a string, throw a
 * JsonException with JsonError::STATE.  Numbers are stored as a 64-bit
 * integer, or as the closest double if they do not fit in one.  A string, an
 * array or an object can have up to 2^32 - 1 characters, values or members.
 *
 * Copying and destroying a value calls a function for each level of arrays and
 * objects.  A value cannot be moved into an array or object inside of it.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  Allocator
 *          a standard allocator for any type.  It is rebound as needed, and
 *          must return normal pointers.
 * @since   1.0
 */
template<class Char, class Allocator = std::allocator<char> >
class BasicJsonValue
{
private:
    template<class T>
    using RebindAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<T>;

public:
    /**
     * The character type.
     *
     * @since   1.0
     */
    typedef Char        char_type;

    /**
     * The allocator type.
     *
     * @since   1.0
     */
    typedef Allocator   allocator_type;

    /**
     * The type of the strings returned by getString ().
     *
     * @since   1.0
     */
    typedef BasicStringRef<Char>    string_ref_type;

    /**
     * The type of a member of an object.
     *
     * @since   1.0
     */
    typedef BasicJsonMember<Char, Allocator>    Member;

    /**
     * The type of the view of an array, which getArray () returns.
     *
     * @since   1.0
     */
    typedef BasicJsonArray<BasicJsonValue>          Array;

    /**
     * The type of the view of an array that is const.
     *
     * @since   1.0
     */
    typedef BasicJsonArray<const BasicJsonValue>    ConstArray;

    /**
     * The type of the view of an object, which getObject () returns.
     *
     * @since   1.0
     */
    typedef BasicJsonObject<BasicJsonValue>         Object;

    /**
     * The type of the view of an object that is const.
     *
     * @since   1.0
     */
    typedef BasicJsonObject<const BasicJsonValue>   ConstObject;

    /**
     * Whether a value frees its memory by itself, when it is destroyed or
     * changed.  This is true for allocators without state, such as
     * std::allocator.  Only then can a value be copied without giving the
     * allocator.
     *
     * @since   1.0
     */
    static const bool FREES_MEMORY = std::is_empty<Allocator>::value;

    /**
     * The largest number of characters of a string, or of values or members
     * of an array or object.
     *
     * @since   1.0
     */
    static const std::size_t MAX_SIZE = 0xffffffffu;

    /**
     * Constructor for null.
     *
     * @since   1.0
     */
    BasicJsonValue () noexcept { setKind (KIND_NULL); }

    /**
     * Constructor for null.
     *
     * @since   1.0
     */
    BasicJsonValue (std::nullptr_t) noexcept { setKind (KIND_NULL); }

    /**
     * Constructor for a boolean.  This does not convert other types to bool.
     *
     * @tparam  T
     *          bool.
     * @param   value
     *          the boolean.
     * @since   1.0
     */
    template<class T, typename std::enable_if<std::is_same<T, bool>::value, int>::type = 0>
    BasicJsonValue (T value) noexcept { setKind (value ? KIND_TRUE : KIND_FALSE); }

    /**
     * Constructor for an integer.
     *
     * @tparam  T
     *          the integer type.
     * @param   value
     *          the integer, of any type except for characters.
     * @since   1.0
     */
    template<class T, typename std::enable_if<IsJsonInteger<T>::value, int>::type = 0>
    BasicJsonValue (T value) noexcept
    {
        static_assert (sizeof (T) <= sizeof (std::int64_t), "the integer type is too large");

        if (value > 0 && static_cast<std::uint64_t> (value) > static_cast<std::uint64_t> (INT64_MAX))
        {
            setKind (KIND_UINT);
            m_data.large.uintValue = static_cast<std::uint64_t> (value);
        }
        else
        {
            setKind (KIND_INT);
            m_data.large.intValue = static_cast<std::int64_t> (value);
        }
    }

    /**
     * Constructor for a floating point number.  This does not convert
     * characters to numbers.
     *
     * @tparam  T
     *          the floating point type.
     * @param   value
     *          the number.
     * @since   1.0
     */
    template<class T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0>
    BasicJsonValue (T value) noexcept
    {
        setKind (KIND_DOUBLE);
        m_data.large.doubleValue = static_cast<double> (value);
    }

    /**
     * Constructor for a string.
     *
     * @param   text
     *          the text, which is copied.
     * @param   allocator
     *          the allocator for the copy, which is needed only if the text is
     *          longer than a few characters.
     * @throws  JsonException
     *          with JsonError::RANGE if the text is longer than MAX_SIZE.
     * @since   1.0
     */
    BasicJsonValue (const BasicStringRef<Char>& text, const Allocator& allocator = Allocator ())
    {
        setString (text, allocator);
    }

    /**
     * Constructor for a string.
     *
     * @param   text
     *          the NUL terminated text, which is copied.
     * @param   allocator
     *          the allocator for the copy.
     * @throws  JsonException
     *          with JsonError::RANGE if the text is longer than MAX_SIZE.
     * @since   1.0
     */
    BasicJsonValue (const Char* text, const Allocator& allocator = Allocator ())
    {
        setString (BasicStringRef<Char> (text), allocator);
    }

    /**
     * Not available, since 0 would be a const Char*.
     *
     * @since   1.0
     */
    BasicJsonValue (std::nullptr_t, const Allocator&) = delete;

    /**
     * Constructor for a string.
     *
     * @tparam  Traits
     *          the character traits of the text.
     * @tparam  StringAllocator
     *          the allocator of the text.
     * @param   text
     *          the text, which is copied.
     * @param   allocator
     *          the allocator for the copy.
     * @throws  JsonException
     *          with JsonError::RANGE if the text is longer than MAX_SIZE.
     * @since   1.0
     */
    template<class Traits, class StringAllocator>
    BasicJsonValue (const std::basic_string<Char, Traits, StringAllocator>& text,
                    const Allocator& allocator = Allocator ())
    {
        setString (BasicStringRef<Char> (text.data (), text.size ()), allocator);
    }

    /**
     * Copy a value and everything in it.  This is only available if
     * FREES_MEMORY is true.
     *
     * @param   other
     *          the value to copy.
     * @since   1.0
     */
    BasicJsonValue (const BasicJsonValue& other)
    {
        static_assert (FREES_MEMORY, "copying a value needs the allocator: use BasicJsonValue (other, allocator)");
        copy (other, Allocator ());
    }

    /**
     * Copy a value and everything in it.
     *
     * @param   other
     *          the value to copy.
     * @param   allocator
     *          the allocator for the copy.
     * @since   1.0
     */
    BasicJsonValue (const BasicJsonValue& other, const Allocator& allocator)
    {
        copy (other, allocator);
    }

    /**
     * Move a value.
     *
     * @param   other
     *          the value to move.  It is null afterwards.
     * @since   1.0
     */
    BasicJsonValue (BasicJsonValue&& other) noexcept
    : m_data (other.m_data)
    {
        other.setKind (KIND_NULL);
    }

    /**
     * Destructor.  It frees the memory if FREES_MEMORY is true.
     *
     * @since   1.0
     */
    ~BasicJsonValue ()
    {
        if (m_data.large.kind >= KIND_STRING)
        {
            freeOwn (std::integral_constant<bool, FREES_MEMORY> ());
        }
    }

    /**
     * Copy a value and everything in it.  This is only available if
     * FREES_MEMORY is true.
     *
     * @param   other
     *          the value to copy.
     * @return  this value.
     * @since   1.0
     */
    BasicJsonValue&
    operator= (const BasicJsonValue& other)
    {
        static_assert (FREES_MEMORY, "copying a value needs the allocator: use BasicJsonValue (other, allocator)");
        BasicJsonValue copy (other);
        swap (copy);
        return *this;
    }

    /**
     * Move a value.  The old value of this one is freed if FREES_MEMORY is
     * true.
     *
     * @param   other
     *          the value to move.  It is null afterwards, unless it is this
     *          value.
     * @return  this value.
     * @since   1.0
     */
    BasicJsonValue&
    operator= (BasicJsonValue&& other) noexcept
    {
        // other can be inside of this value.
        BasicJsonValue moved (std::move (other));
        swap (moved);
        return *this;
    }

    /**
     * Swap two values.  This does not copy their content.
     *
     * @param   other
     *          the other value.
     * @since   1.0
     */
    void
    swap (BasicJsonValue& other) noexcept
    {
        std::swap (m_data, other.m_data);
    }

    /**
     * Free the memory of this value and of everything in it, and make it
     * null.  This is needed only for an allocator with state, if its memory
     * is not freed at once.
     *
     * @param   allocator
     *          the allocator that the memory came from.
     * @since   1.0
     */
    void
    destroy (const Allocator& allocator) noexcept
    {
        freeAll (allocator);
        setKind (KIND_NULL);
    }

    /**
     * Create an empty array.  It needs no memory until values are added with
     * getArray ().
     *
     * @return  the array.
     * @since   1.0
     */
    static BasicJsonValue
    createArray () noexcept
    {
        BasicJsonValue value;
        value.m_data.large.kind = KIND_ARRAY;
        value.m_data.large.items = nullptr;
        return value;
    }

    /**
     * Create an empty object.  It needs no memory until members are added with
     * getObject ().
     *
     * @return  the object.
     * @since   1.0
     */
    static BasicJsonValue
    createObject () noexcept
    {
        BasicJsonValue value;
        value.m_data.large.kind = KIND_OBJECT;
        value.m_data.large.items = nullptr;
        return value;
    }

    /**
     * Get the type.
     *
     * @return  the type of the value.
     * @since   1.0
     */
    JsonType
    getType () const noexcept
    {
        switch (m_data.large.kind)
        {
            case KIND_NULL:
                return JsonType::NULL_VALUE;
            case KIND_FALSE:
            case KIND_TRUE:
                return JsonType::BOOLEAN;
            case KIND_SHORT_STRING:
            case KIND_STRING:
                return JsonType::STRING;
            case KIND_ARRAY:
                return JsonType::ARRAY;
            case KIND_OBJECT:
                return JsonType::OBJECT;
            default:
                return JsonType::NUMBER;
        }
    }

    /**
     * Check if this is null.
     *
     * @return  whether this is null.
     * @since   1.0
     */
    bool isNull () const noexcept { return m_data.large.kind == KIND_NULL; }

    /**
     * Check if this is true or false.
     *
     * @return  whether this is true or false.
     * @since   1.0
     */
    bool isBool () const noexcept { return getType () == JsonType::BOOLEAN; }

    /**
     * Check if this is a number.
     *
     * @return  whether this is a number.
     * @since   1.0
     */
    bool isNumber () const noexcept { return getType () == JsonType::NUMBER; }

    /**
     * Check if this is a string.
     *
     * @return  whether this is a string.
     * @since   1.0
     */
    bool isString () const noexcept { return getType () == JsonType::STRING; }

    /**
     * Check if this is an array.
     *
     * @return  whether this is an array.
     * @since   1.0
     */
    bool isArray () const noexcept { return m_data.large.kind == KIND_ARRAY; }

    /**
     * Check if this is an object.
     *
     * @return  whether this is an object.
     * @since   1.0
     */
    bool isObject () const noexcept { return m_data.large.kind == KIND_OBJECT; }

    /**
     * Get a boolean.
     *
     * @return  the boolean.
     * @throws  JsonException
     *          with JsonError::STATE if this is not a boolean.
     * @since   1.0
     */
    bool
    getBool () const
    {
        if (!isBool ())
        {
            throwTypeError ("getBool ()");
        }
        return m_data.large.kind == KIND_TRUE;
    }

    /**
     * Check if a number is an integer, which means it was created from one, or
     * was written without a fraction or exponent.
     *
     * @return  whether the number is an integer of any size.
     * @throws  JsonException
     *          with JsonError::STATE if this is not a number.
     * @since   1.0
     */
    bool
    isIntegralNumber () const
    {
        if (!isNumber ())
        {
            throwTypeError ("isIntegralNumber ()");
        }
        return m_data.large.kind != KIND_DOUBLE;
    }

    /**
     * Check if getInt () works for a type.
     *
     * @tparam  Int
     *          the integer type.
     * @return  whether this is a number that fits in the type, and for which
     *          isIntegralNumber () is true.  This is false for other values,
     *          such as strings.
     * @since   1.0
     */
    template<class Int = std::int64_t>
    bool
    isInt () const noexcept
    {
        static_assert (std::is_integral<Int>::value && !std::is_same<Int, bool>::value,
                       "isInt () requires an integer type");
        static_assert (sizeof (Int) <= sizeof (std::int64_t), "the integer type is too large");

        switch (m_data.large.kind)
        {
            case KIND_INT:
                if (m_data.large.intValue < 0)
                {
                    return std::is_signed<Int>::value &&
                           m_data.large.intValue >= static_cast<std::int64_t> ((std::numeric_limits<Int>::min) ());
                }
                return static_cast<std::uint64_t> (m_data.large.intValue) <= getMax<Int> ();
            case KIND_UINT:
                return m_data.large.uintValue <= getMax<Int> ();
            case KIND_INTEGRAL_DOUBLE:
                // It is -0 or too large.
                return std::fpclassify (m_data.large.doubleValue) == FP_ZERO;
            default:
                return false;
        }
    }

    /**
     * Get a number as an integer.
     *
     * This does not truncate.
     *
     * @tparam  Int
     *          the integer type.
     * @return  the number.
     * @throws  JsonException
     *          with JsonError::STATE if this is not a number, or with
     *          JsonError::RANGE if isInt () is false for the type.
     * @since   1.0
     */
    template<class Int = std::int64_t>
    Int
    getInt () const
    {
        if (!isInt<Int> ())
        {
            if (!isNumber ())
            {
                throwTypeError ("getInt ()");
            }
            throw JsonException (JsonError::RANGE, isIntegralNumber () ? "the number is out of range"
                                                                       : "the number is not an integer");
        }
        switch (m_data.large.kind)
        {
            case KIND_INT:
                return static_cast<Int> (m_data.large.intValue);
            case KIND_UINT:
                return static_cast<Int> (m_data.large.uintValue);
            default:
                return 0;       // -0
        }
    }

    /**
     * Get a number as a double.
     *
     * @return  the closest double.
     * @throws  JsonException
     *          with JsonError::STATE if this is not a number.
     * @since   1.0
     */
    double
    getDouble () const
    {
        switch (m_data.large.kind)
        {
            case KIND_INT:
                return static_cast<double> (m_data.large.intValue);
            case KIND_UINT:
                return static_cast<double> (m_data.large.uintValue);
            case KIND_DOUBLE:
            case KIND_INTEGRAL_DOUBLE:
                return m_data.large.doubleValue;
            default:
                throwTypeError ("getDouble ()");
        }
    }

    /**
     * Get the text of a string.
     *
     * @return  the text, which is valid until this value is changed, moved or
     *          destroyed.
     * @throws  JsonException
     *          with JsonError::STATE if this is not a string.
     * @since   1.0
     */
    string_ref_type
    getString () const
    {
        if (!isString ())
        {
            throwTypeError ("getString ()");
        }
        return getText ();
    }

    /**
     * Copy the text of a string.
     *
     * @tparam  Str
     *          any string type with assign (const Char*, size), such as
     *          std::string, or std::u16string for UTF-16.
     * @param   str
     *          the string to assign the text to.
     * @throws  JsonException
     *          with JsonError::STATE if this is not a string.
     * @since   1.0
     */
    template<class Str>
    void
    getString (Str& str) const
    {
        const string_ref_type text = getString ();
        str.assign (text.data (), text.size ());
    }

    /**
     * Get an array.
     *
     * @return  a view of the array, which is valid as long as this value is
     *          an array and is not moved.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an array.
     * @since   1.0
     */
    Array
    getArray ()
    {
        if (!isArray ())
        {
            throwTypeError ("getArray ()");
        }
        return Array (*this);
    }

    /**
     * Get an array.
     *
     * @return  a view of the array, which is valid as long as this value is
     *          an array and is not moved.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an array.
     * @since   1.0
     */
    ConstArray
    getArray () const
    {
        if (!isArray ())
        {
            throwTypeError ("getArray ()");
        }
        return ConstArray (*this);
    }

    /**
     * Get an object.
     *
     * @return  a view of the object, which is valid as long as this value is
     *          an object and is not moved.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    Object
    getObject ()
    {
        if (!isObject ())
        {
            throwTypeError ("getObject ()");
        }
        return Object (*this);
    }

    /**
     * Get an object.
     *
     * @return  a view of the object, which is valid as long as this value is
     *          an object and is not moved.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    ConstObject
    getObject () const
    {
        if (!isObject ())
        {
            throwTypeError ("getObject ()");
        }
        return ConstObject (*this);
    }

    /**
     * Get the size of an array or object.
     *
     * @return  the number of values in it.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an array or object.
     * @since   1.0
     */
    std::size_t
    size () const
    {
        if (!isArray () && !isObject ())
        {
            throwTypeError ("size ()");
        }
        return m_data.large.size;
    }

    /**
     * Get a value of an array.
     *
     * @param   index
     *          the index, starting from 0.
     * @return  the value.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if the array is not that long, or with
     *          JsonError::STATE if this is not an array.
     * @since   1.0
     */
    BasicJsonValue&
    operator[] (std::size_t index)
    {
        const Array array = getArray ();
        if (index >= array.size ())
        {
            throw JsonException (JsonError::NOT_FOUND, "the index is not in the array");
        }
        return array[index];
    }

    /**
     * Get a value of an array.
     *
     * @param   index
     *          the index, starting from 0.
     * @return  the value.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if the array is not that long, or with
     *          JsonError::STATE if this is not an array.
     * @since   1.0
     */
    const BasicJsonValue&
    operator[] (std::size_t index) const
    {
        return const_cast<BasicJsonValue&> (*this)[index];
    }

    /**
     * Get a value of an object.  This does not add the key.
     *
     * @param   key
     *          the key.
     * @return  the value.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if the object does not have the key,
     *          or with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    BasicJsonValue& operator[] (const BasicStringRef<Char>& key) { return getObject ()[key]; }

    /**
     * Get a value of an object.  This does not add the key.
     *
     * @param   key
     *          the key.
     * @return  the value.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if the object does not have the key,
     *          or with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    const BasicJsonValue& operator[] (const BasicStringRef<Char>& key) const { return getObject ()[key]; }

    /**
     * Find a value of an object.
     *
     * @param   key
     *          the key.
     * @return  the value, or nullptr if the object does not have the key.  If
     *          the key is there more than once, this is the last one.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    BasicJsonValue* find (const BasicStringRef<Char>& key) { return getObject ().find (key); }

    /**
     * Find a value of an object.
     *
     * @param   key
     *          the key.
     * @return  the value, or nullptr if the object does not have the key.  If
     *          the key is there more than once, this is the last one.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    const BasicJsonValue* find (const BasicStringRef<Char>& key) const { return getObject ().find (key); }

    /**
     * Find a value in this one with a JSON Pointer (RFC 6901), such as
     * "/items/0/id".
     *
     * Each part follows a /, and is a key of an object or an index of an array.
     * In a key, ~1 stands for / and ~0 for ~.  The empty pointer is this value.
     *
     * @param   pointer
     *          the pointer.
     * @return  the value, or nullptr if it is not there.  If a key is there
     *          more than once, this is the last one.
     * @throws  JsonException
     *          with JsonError::SYNTAX if the pointer is not valid, since it
     *          does not start with a /, or has a ~ without 0 or 1 after it.
     * @since   1.0
     */
    BasicJsonValue*
    findPointer (const BasicStringRef<Char>& pointer)
    {
        checkPointer (pointer);
        BasicJsonValue* value = this;
        const Char* pos = pointer.begin ();
        while (value != nullptr && pos != pointer.end ())
        {
            const Char* const begin = pos + 1;      // after the /
            pos = std::find (begin, pointer.end (), static_cast<Char> ('/'));
            value = value->findPart (begin, pos);
        }
        return value;
    }

    /**
     * Find a value in this one with a JSON Pointer (RFC 6901), such as
     * "/items/0/id".
     *
     * Each part follows a /, and is a key of an object or an index of an array.
     * In a key, ~1 stands for / and ~0 for ~.  The empty pointer is this value.
     *
     * @param   pointer
     *          the pointer.
     * @return  the value, or nullptr if it is not there.  If a key is there
     *          more than once, this is the last one.
     * @throws  JsonException
     *          with JsonError::SYNTAX if the pointer is not valid, since it
     *          does not start with a /, or has a ~ without 0 or 1 after it.
     * @since   1.0
     */
    const BasicJsonValue*
    findPointer (const BasicStringRef<Char>& pointer) const
    {
        return const_cast<BasicJsonValue*> (this)->findPointer (pointer);
    }

    /**
     * Find a value in this one with a JSON Pointer (RFC 6901), and create it
     * and the objects and arrays on the way to it if they are not there.
     *
     * A value that is created is null.  The part - of a pointer adds a value
     * at the end of an array, and so does the index that is the size of the
     * array.  An object or array that is created for the next part is an
     * array if the next part is 0 or -, and an object otherwise.  A null on
     * the way is replaced in the same way.
     *
     * Nothing is changed if this throws.
     *
     * @param   pointer
     *          the pointer.
     * @param   allocator
     *          the allocator for the keys and values that are created, and the
     *          objects and arrays that grow.
     * @return  the value, which stays valid until the object or array it is
     *          in is changed.
     * @throws  JsonException
     *          with JsonError::SYNTAX if the pointer is not valid, with
     *          JsonError::STATE if a part of it is in a value that is not an
     *          object, array or null, or with JsonError::NOT_FOUND if a part
     *          in an array is not an index, or is past the end of the array.
     * @since   1.0
     */
    BasicJsonValue&
    createPointer (const BasicStringRef<Char>& pointer, const Allocator& allocator = Allocator ())
    {
        checkPointer (pointer);
        // Find the errors before anything is changed.
        BasicJsonValue* value = this;
        const Char* pos = pointer.begin ();
        while (pos != pointer.end ())
        {
            const Char* const begin = pos + 1;      // after the /
            const Char* const next = std::find (begin, pointer.end (), static_cast<Char> ('/'));
            BasicJsonValue* const part = value->findExistingPart (begin, next);
            if (part == nullptr)
            {
                break;
            }
            value = part;
            pos = next;
        }
        if (pos == pointer.end ())
        {
            return *value;
        }
        // The pointer can be a string in this value, which may move once a
        // part is added.  So what is after the first new part is created on
        // its own, and moved into that part at the end.
        const Char* const first = pos + 1;
        const Char* const firstEnd = std::find (first, pointer.end (), static_cast<Char> ('/'));
        BasicJsonValue rest;
        BasicJsonValue* created = nullptr;      // in the memory of rest
        const bool wasNull = value->isNull ();
        try
        {
            for (pos = firstEnd; pos != pointer.end ();)
            {
                const Char* const begin = pos + 1;
                pos = std::find (begin, pointer.end (), static_cast<Char> ('/'));
                created = &(created == nullptr ? rest : *created).createPart (begin, pos, allocator);
            }
            value = &value->createPart (first, firstEnd, allocator);
        }
        catch (...)
        {
            rest.destroy (allocator);
            if (wasNull)
            {
                value->setKind (KIND_NULL);     // it can be an empty object or array now
            }
            throw;
        }
        *value = std::move (rest);
        return created == nullptr ? *value : *created;
    }

    /**
     * Set a value in this one with a JSON Pointer (RFC 6901), and create the
     * objects and arrays on the way to it as createPointer () does.
     *
     * Nothing is changed if this throws, but the new value is freed.
     *
     * @param   pointer
     *          the pointer.
     * @param   value
     *          the new value.
     * @param   allocator
     *          the allocator for the keys and values that are created, and the
     *          objects and arrays that grow.  The new value must use it too.
     * @return  the value in this one.
     * @throws  JsonException
     *          in the same cases as createPointer ().
     * @since   1.0
     */
    BasicJsonValue&
    setPointer (const BasicStringRef<Char>& pointer, BasicJsonValue value, const Allocator& allocator = Allocator ())
    {
        BasicJsonValue* target;
        try
        {
            target = &createPointer (pointer, allocator);
        }
        catch (...)
        {
            value.destroy (allocator);
            throw;
        }
        *target = std::move (value);
        return *target;
    }

    /**
     * Remove a value from this one with a JSON Pointer (RFC 6901).
     *
     * A key is removed from an object as BasicJsonObject::remove () does, so
     * all members with it are removed.  The values after an element of an
     * array move to the front.  The value is freed if FREES_MEMORY is true.
     *
     * @param   pointer
     *          the pointer, which must not be empty.
     * @return  whether the value was there.
     * @throws  JsonException
     *          with JsonError::SYNTAX if the pointer is not valid, or with
     *          JsonError::STATE if it is empty.
     * @since   1.0
     */
    bool
    removePointer (const BasicStringRef<Char>& pointer)
    {
        checkPointer (pointer);
        if (pointer.empty ())
        {
            throw JsonException (JsonError::STATE, "the value of the empty JSON Pointer cannot be removed");
        }
        const Char* last = pointer.end ();
        while (*--last != '/')
        {
        }
        BasicJsonValue* const parent = findPointer (BasicStringRef<Char> (pointer.begin (),
                                                                          static_cast<std::size_t> (last - pointer.begin ())));
        if (parent == nullptr)
        {
            return false;
        }
        if (parent->isObject ())
        {
            const Member* const member = parent->findPartMember (last + 1, pointer.end ());
            if (member == nullptr)
            {
                return false;
            }
            parent->removeMembers (member->getKey ());
            return true;
        }
        if (!parent->isArray ())
        {
            return false;
        }
        const Array array = parent->getArray ();
        const std::size_t index = getIndex (last + 1, pointer.end (), array.size ());
        if (index >= array.size ())
        {
            return false;
        }
        array.erase (array.begin () + index);
        return true;
    }

    /**
     * Compare two values with everything in them.
     *
     * Numbers are equal if they have the same value, so 2 and 2.0 are.  The
     * order of the members of an object does not matter, except for those with
     * the same key.
     *
     * @param   a
     *          a value.
     * @param   b
     *          the other value.
     * @return  whether they are equal.
     * @since   1.0
     */
    friend bool operator== (const BasicJsonValue& a, const BasicJsonValue& b) { return a.equals (b); }

    /**
     * Compare two values with everything in them.
     *
     * @param   a
     *          a value.
     * @param   b
     *          the other value.
     * @return  whether they are not equal.
     * @since   1.0
     */
    friend bool operator!= (const BasicJsonValue& a, const BasicJsonValue& b) { return !a.equals (b); }

    /**
     * Create an integer that is too large for 64 bits, or -0.
     *
     * @param   value
     *          the closest double.
     * @return  a number for which isIntegralNumber () is true.
     * @since   1.0
     */
    static BasicJsonValue
    createLargeInteger (double value) noexcept
    {
        BasicJsonValue number (value);
        number.m_data.large.kind = KIND_INTEGRAL_DOUBLE;
        return number;
    }

private:
    // It writes the numbers without going through the checks of getInt ().
    template<class Output, class WriterAllocator>
    friend class JsonWriter;
    // They build arrays and objects from values that are already there.
    template<class Reader>
    friend class ValueReader;
    friend class BasicJsonArray<BasicJsonValue>;
    friend class BasicJsonArray<const BasicJsonValue>;
    friend class BasicJsonObject<BasicJsonValue>;
    friend class BasicJsonObject<const BasicJsonValue>;
    friend class BasicJsonMember<Char, Allocator>;

    // Those from KIND_STRING on have memory.
    enum Kind : unsigned char
    {
        KIND_NULL,
        KIND_FALSE,
        KIND_TRUE,
        KIND_INT,
        KIND_UINT,              // larger than the largest KIND_INT
        KIND_DOUBLE,
        KIND_INTEGRAL_DOUBLE,   // an integer that does not fit in the others
        KIND_SHORT_STRING,
        KIND_STRING,
        KIND_ARRAY,
        KIND_OBJECT
    };

    // The block of an array or object has more room than its size.  The number
    // of items that fit is then in the first item after the last one, so that
    // a block that is full, as those that readValue () makes, needs nothing
    // more than RapidJSON.
    static const unsigned char HAS_ROOM = 1;

    struct Large
    {
        Kind            kind;
        unsigned char   flags;      // HAS_ROOM, for an array or object
        std::uint32_t   size;       // of a long string, array or object
        union
        {
            std::int64_t    intValue;
            std::uint64_t   uintValue;
            double          doubleValue;
            Char*           text;
            void*           items;  // values of an array, or members of an object
        };
    };

    /** The longest text that is stored in the value. */
    static const std::size_t MAX_SHORT = (sizeof (Large) - 2) / sizeof (Char);

    struct Short
    {
        Kind            kind;
        unsigned char   size;
        Char            text[MAX_SHORT];
    };

    union Data
    {
        Large   large;      // its kind is always valid
        Short   small;
    };

    /** Set the kind, and all the rest, since moving a value copies all of it. */
    void
    setKind (Kind kind) noexcept
    {
        m_data.large.kind = kind;
        m_data.large.flags = 0;
        m_data.large.size = 0;
        m_data.large.intValue = 0;
    }

    template<class Int>
    static std::uint64_t
    getMax ()
    {
        return static_cast<std::uint64_t> ((std::numeric_limits<Int>::max) ());
    }

    [[noreturn]] void
    throwTypeError (const char* function) const
    {
        char msg[96];
        std::snprintf (msg, sizeof (msg), "%s cannot be called on %s", function, getTypeName (getType ()));
        throw JsonException (JsonError::STATE, msg);
    }

    static void
    checkPointer (const BasicStringRef<Char>& pointer)
    {
        const Char* const end = pointer.end ();
        bool valid = pointer.empty () || *pointer.begin () == '/';
        for (const Char* pos = pointer.begin (); pos != end; ++pos)
        {
            valid &= *pos != '~' || (pos + 1 != end && (pos[1] == '0' || pos[1] == '1'));
        }
        if (!valid)
        {
            throw JsonException (JsonError::SYNTAX, "the JSON Pointer is not valid");
        }
    }

    /** Find the last member of an object for a part of a JSON Pointer that is valid. */
    Member*
    findPartMember (const Char* pos, const Char* end) const noexcept
    {
        const BasicStringRef<Char> part (pos, static_cast<std::size_t> (end - pos));
        const bool escaped = std::find (pos, end, static_cast<Char> ('~')) != end;
        Member* const members = getItems<Member> ();
        for (std::size_t i = m_data.large.size; i != 0; --i)
        {
            const BasicStringRef<Char> key = members[i - 1].getKey ();
            if (escaped ? isPart (key, pos, end) : key == part)
            {
                return &members[i - 1];
            }
        }
        return nullptr;
    }

    /** Find the value for a part of a JSON Pointer that is valid. */
    BasicJsonValue*
    findPart (const Char* pos, const Char* end)
    {
        if (isObject ())
        {
            Member* const member = findPartMember (pos, end);
            return member == nullptr ? nullptr : &member->m_value;
        }
        if (!isArray ())
        {
            return nullptr;
        }
        const Array array = getArray ();
        const std::size_t index = getIndex (pos, end, array.size ());
        return index < array.size () ? &array[index] : nullptr;
    }

    /**
     * Get the index of a part of a JSON Pointer.
     *
     * @return  the index, or a number larger than the size if it is not an
     *          index, or is larger than the size.
     */
    static std::size_t
    getIndex (const Char* pos, const Char* end, std::size_t size)
    {
        const std::size_t invalid = (std::numeric_limits<std::size_t>::max) ();
        if (pos == end || (*pos == '0' && end - pos != 1))
        {
            return invalid;
        }
        std::size_t index = 0;
        for (; pos != end; ++pos)
        {
            // The index stays below 10 times the size, so it cannot overflow.
            if (*pos < '0' || *pos > '9' || index > size / 10)
            {
                return invalid;
            }
            index = index * 10 + static_cast<std::size_t> (*pos - '0');
        }
        return index;
    }

    /** Make this value, which is null, the key for a part of a JSON Pointer that is valid. */
    void
    setPartKey (const Char* pos, const Char* end, const Allocator& allocator)
    {
        const std::size_t escapes = static_cast<std::size_t> (std::count (pos, end, static_cast<Char> ('~')));
        Char* text = createText (static_cast<std::size_t> (end - pos) - escapes, allocator);
        while (pos != end)
        {
            Char ch = *pos++;
            if (ch == '~')
            {
                ch = *pos++ == '0' ? '~' : '/';
            }
            *text++ = ch;
        }
    }

    /**
     * Find the value for a part of a JSON Pointer for createPointer ().
     *
     * @return  the value, or nullptr if it has to be created.
     * @throws  JsonException
     *          if it cannot be created.
     */
    BasicJsonValue*
    findExistingPart (const Char* pos, const Char* end)
    {
        if (isNull ())
        {
            return nullptr;
        }
        if (isObject ())
        {
            return findPart (pos, end);
        }
        if (!isArray ())
        {
            char msg[96];
            std::snprintf (msg, sizeof (msg), "the JSON Pointer has a part in %s", getTypeName (getType ()));
            throw JsonException (JsonError::STATE, msg);
        }
        const Array array = getArray ();
        if (end - pos == 1 && *pos == '-')
        {
            return nullptr;
        }
        const std::size_t index = getIndex (pos, end, array.size ());
        if (index < array.size ())
        {
            return &array[index];
        }
        if (index > array.size ())
        {
            throw JsonException (JsonError::NOT_FOUND, "the JSON Pointer has a part that is not an index of the array");
        }
        return nullptr;
    }

    /** Create the value for a part of a JSON Pointer, after findExistingPart (). */
    BasicJsonValue&
    createPart (const Char* pos, const Char* end, const Allocator& allocator)
    {
        if (isNull ())
        {
            const bool array = end - pos == 1 && (*pos == '-' || *pos == '0');
            *this = array ? createArray () : createObject ();
        }
        if (isObject ())
        {
            BasicJsonValue key;
            key.setPartKey (pos, end, allocator);
            return addNull (key, allocator);
        }
        return getArray ().push_back (BasicJsonValue (), allocator);
    }

    /** Check if a key is the one of a part of a JSON Pointer that has a ~. */
    static bool
    isPart (const BasicStringRef<Char>& key, const Char* pos, const Char* end)
    {
        for (Char ch : key)
        {
            if (pos == end)
            {
                return false;
            }
            Char expected = *pos++;
            if (expected == '~')
            {
                expected = *pos++ == '0' ? '~' : '/';
            }
            if (ch != expected)
            {
                return false;
            }
        }
        return pos == end;
    }

    bool
    equals (const BasicJsonValue& other) const
    {
        const JsonType type = getType ();
        if (type != other.getType ())
        {
            return false;
        }
        switch (type)
        {
            case JsonType::NUMBER:
                return equalsNumber (other);
            case JsonType::STRING:
                return getText () == other.getText ();
            case JsonType::ARRAY:
                return equalsArray (other);
            case JsonType::OBJECT:
                return equalsObject (other);
            default:
                return m_data.large.kind == other.m_data.large.kind;
        }
    }

    bool isDouble () const { return m_data.large.kind == KIND_DOUBLE || m_data.large.kind == KIND_INTEGRAL_DOUBLE; }

    bool
    equalsNumber (const BasicJsonValue& other) const
    {
        if (isDouble ())
        {
            return other.isDouble () ? m_data.large.doubleValue == other.m_data.large.doubleValue
                                     : other.equalsDouble (m_data.large.doubleValue);
        }
        if (other.isDouble ())
        {
            return equalsDouble (other.m_data.large.doubleValue);
        }
        // Each integer has only one kind.
        return m_data.large.kind == other.m_data.large.kind && m_data.large.uintValue == other.m_data.large.uintValue;
    }

    /**
     * Compare an integer with a double.  Converting the integer would make
     * some equal that are not.
     */
    bool
    equalsDouble (double value) const
    {
        const double limit = 9223372036854775808.0;     // 2^63
        if (m_data.large.kind == KIND_UINT)
        {
            return value >= limit && value < 2 * limit && static_cast<std::uint64_t> (value) == m_data.large.uintValue;
        }
        return value >= -limit && value < limit && static_cast<std::int64_t> (value) == m_data.large.intValue &&
               value == std::trunc (value);
    }

    bool
    equalsArray (const BasicJsonValue& other) const
    {
        const std::size_t size = m_data.large.size;
        if (size != other.m_data.large.size)
        {
            return false;
        }
        const BasicJsonValue* const values = getItems<BasicJsonValue> ();
        const BasicJsonValue* const otherValues = other.getItems<BasicJsonValue> ();
        for (std::size_t i = 0; i < size; ++i)
        {
            if (!values[i].equals (otherValues[i]))
            {
                return false;
            }
        }
        return true;
    }

    bool
    equalsObject (const BasicJsonValue& other) const
    {
        const std::size_t size = m_data.large.size;
        if (size != other.m_data.large.size)
        {
            return false;
        }
        const Member* const members = getItems<Member> ();
        const Member* const otherMembers = other.getItems<Member> ();
        std::size_t start = 0;
        for (; start < size && members[start].getKey () == otherMembers[start].getKey (); ++start)
        {
            if (!members[start].m_value.equals (otherMembers[start].m_value))
            {
                return false;
            }
        }
        if (start == size)
        {
            return true;
        }

        // The rest has another order.  One block holds the pointers of both.
        const std::size_t count = size - start;
        const std::unique_ptr<void, FreeBlock> block (::operator new (2 * count * sizeof (const Member*)));
        const Member** const sorted = static_cast<const Member**> (block.get ());
        const Member** const otherSorted = sorted + count;
        sortMembers (start, sorted);
        other.sortMembers (start, otherSorted);
        for (std::size_t i = 0; i < count; ++i)
        {
            if (sorted[i]->getKey () != otherSorted[i]->getKey () ||
                !sorted[i]->m_value.equals (otherSorted[i]->m_value))
            {
                return false;
            }
        }
        return true;
    }

    /** Frees memory from operator new. */
    struct FreeBlock
    {
        void
        operator() (void* block) const noexcept
        {
            ::operator delete (block);
        }
    };

    /** Sort the members from start by key into sorted, and those with the same key as they are. */
    void
    sortMembers (std::size_t start, const Member** sorted) const
    {
        const std::size_t count = m_data.large.size - start;
        const Member* const members = getItems<Member> ();
        for (std::size_t i = 0; i < count; ++i)
        {
            sorted[i] = members + start + i;
        }
        std::sort (sorted, sorted + count, [] (const Member* a, const Member* b)
        {
            const BasicStringRef<Char> keyA = a->getKey ();
            const BasicStringRef<Char> keyB = b->getKey ();
            if (keyA.size () != keyB.size ())
            {
                return keyA.size () < keyB.size ();
            }
            const int order = std::char_traits<Char>::compare (keyA.data (), keyB.data (), keyA.size ());
            return order != 0 ? order < 0 : a < b;
        });
    }

    // -- memory -------------------------------------------------------------

    template<class T>
    using Traits = std::allocator_traits<RebindAllocator<T> >;

    template<class T>
    static T*
    allocateItems (const Allocator& allocator, std::size_t count)
    {
        static_assert (std::is_pointer<typename Traits<T>::pointer>::value, "the allocator must return normal pointers");
        RebindAllocator<T> rebound (allocator);
        return cookjson::allocateItems (rebound, count);
    }

    template<class T>
    static void
    deallocateItems (const Allocator& allocator, T* items, std::size_t count) noexcept
    {
        RebindAllocator<T> rebound (allocator);
        Traits<T>::deallocate (rebound, items, static_cast<typename Traits<T>::size_type> (count));
    }

    /** Throws if a string, array or object cannot have this many items. */
    static void
    checkSize (std::size_t size)
    {
        if (size > MAX_SIZE)
        {
            throw JsonException (JsonError::RANGE, "a string, array or object cannot have more than 2^32 - 1 items");
        }
    }

    /** Free the memory of this value, without changing it. */
    void
    freeAll (const Allocator& allocator) noexcept
    {
        switch (m_data.large.kind)
        {
            case KIND_STRING:
                deallocateItems (allocator, m_data.large.text, m_data.large.size);
                break;
            case KIND_ARRAY:
                freeItems<BasicJsonValue> (allocator);
                break;
            case KIND_OBJECT:
                freeItems<Member> (allocator);
                break;
            default:
                break;
        }
    }

    void freeOwn (std::true_type) noexcept { freeAll (Allocator ()); }

    void freeOwn (std::false_type) noexcept {}

    static void freeItem (BasicJsonValue& value, const Allocator& allocator) noexcept { value.freeAll (allocator); }

    static void
    freeItem (Member& member, const Allocator& allocator) noexcept
    {
        member.m_key.freeAll (allocator);
        member.m_value.freeAll (allocator);
    }

    template<class T>
    void
    freeItems (const Allocator& allocator) noexcept
    {
        T* const items = getItems<T> ();
        if (items == nullptr)
        {
            return;
        }
        const std::size_t capacity = getCapacity<T> ();
        for (std::size_t i = 0; i < m_data.large.size; ++i)
        {
            freeItem (items[i], allocator);
        }
        deallocateItems (allocator, items, capacity);
    }

    void
    setString (const BasicStringRef<Char>& text, const Allocator& allocator)
    {
        if (text.size () <= MAX_SHORT)
        {
            m_data.small.kind = KIND_SHORT_STRING;
            m_data.small.size = static_cast<unsigned char> (text.size ());
            if (!text.empty ())
            {
                std::memcpy (m_data.small.text, text.data (), text.size () * sizeof (Char));
            }
            return;
        }
        setLongString (text, allocator);
    }

    /** Out of line, since it allocates anyway, and a long string is rare. */
    COOKJSON_NOINLINE void
    setLongString (const BasicStringRef<Char>& text, const Allocator& allocator)
    {
        std::memcpy (createLongText (text.size (), allocator), text.data (), text.size () * sizeof (Char));
    }

    /**
     * Make this a string, which is not constructed yet or has no memory.
     *
     * @return  where to write its characters.
     */
    Char*
    createText (std::size_t size, const Allocator& allocator)
    {
        if (size > MAX_SHORT)
        {
            return createLongText (size, allocator);
        }
        m_data.small.kind = KIND_SHORT_STRING;
        m_data.small.size = static_cast<unsigned char> (size);
        return m_data.small.text;
    }

    Char*
    createLongText (std::size_t size, const Allocator& allocator)
    {
        checkSize (size);
        Char* const text = allocateItems<Char> (allocator, size);
        setKind (KIND_STRING);
        m_data.large.size = static_cast<std::uint32_t> (size);
        m_data.large.text = text;
        return text;
    }

    string_ref_type
    getText () const
    {
        if (m_data.large.kind == KIND_SHORT_STRING)
        {
            return string_ref_type (m_data.small.text, m_data.small.size);
        }
        return string_ref_type (m_data.large.text, m_data.large.size);
    }

    /**
     * Move a value into memory that has no value yet.  A value can be moved
     * as bytes, and this needs no placement new, which checks for null.
     */
    static void
    relocate (void* to, BasicJsonValue& from) noexcept
    {
        std::memcpy (to, static_cast<const void*> (&from), sizeof (BasicJsonValue));
        from.setKind (KIND_NULL);
    }

    static void
    copyItem (BasicJsonValue* to, const BasicJsonValue& from, const Allocator& allocator)
    {
        BasicJsonValue copy (from, allocator);
        relocate (to, copy);
    }

    static void
    copyItem (Member* to, const Member& from, const Allocator& allocator)
    {
        BasicJsonValue key (from.m_key, allocator);
        try
        {
            BasicJsonValue value (from.m_value, allocator);
            relocate (&to->m_value, value);
        }
        catch (...)
        {
            key.destroy (allocator);
            throw;
        }
        relocate (&to->m_key, key);
    }

    /** Copy a value into this one, which is not constructed yet. */
    void
    copy (const BasicJsonValue& other, const Allocator& allocator)
    {
        switch (other.m_data.large.kind)
        {
            case KIND_STRING:
                setString (other.getText (), allocator);
                break;
            case KIND_ARRAY:
                copyItems<BasicJsonValue> (other, allocator);
                break;
            case KIND_OBJECT:
                copyItems<Member> (other, allocator);
                break;
            default:
                m_data = other.m_data;
                break;
        }
    }

    template<class T>
    void
    copyItems (const BasicJsonValue& other, const Allocator& allocator)
    {
        const std::size_t size = other.m_data.large.size;
        T* items = nullptr;
        if (size != 0)
        {
            items = allocateItems<T> (allocator, size);
            const T* const from = other.getItems<T> ();
            std::size_t done = 0;
            try
            {
                for (; done < size; ++done)
                {
                    copyItem (items + done, from[done], allocator);
                }
            }
            catch (...)
            {
                for (std::size_t i = 0; i < done; ++i)
                {
                    freeItem (items[i], allocator);
                }
                deallocateItems (allocator, items, size);
                throw;
            }
        }
        setKind (other.m_data.large.kind);
        m_data.large.size = static_cast<std::uint32_t> (size);
        m_data.large.items = items;
    }

    /**
     * Make an array or object of items that are moved as bytes, and are not
     * used afterwards.
     */
    template<class T>
    static BasicJsonValue
    createFrom (Kind kind, const void* items, std::size_t count, const Allocator& allocator)
    {
        BasicJsonValue value;
        value.m_data.large.kind = kind;
        value.m_data.large.items = nullptr;
        if (count != 0)
        {
            checkSize (count);
            T* const block = allocateItems<T> (allocator, count);
            // Most are short, and a copy of a fixed size needs no call.
            const char* from = static_cast<const char*> (items);
            for (std::size_t i = 0; i < count; ++i, from += sizeof (T))
            {
                std::memcpy (static_cast<void*> (block + i), from, sizeof (T));
            }
            value.m_data.large.items = block;
            value.m_data.large.size = static_cast<std::uint32_t> (count);
        }
        return value;
    }

    template<class T>
    T* getItems () const noexcept { return static_cast<T*> (m_data.large.items); }

    template<class T>
    std::size_t
    getCapacity () const noexcept
    {
        if ((m_data.large.flags & HAS_ROOM) == 0)
        {
            return m_data.large.size;
        }
        std::size_t capacity;
        std::memcpy (&capacity, static_cast<const void*> (getItems<T> () + m_data.large.size), sizeof (capacity));
        return capacity;
    }

    template<class T>
    void
    setSize (std::size_t size, std::size_t capacity) noexcept
    {
        static_assert (sizeof (T) >= sizeof (std::size_t), "the capacity must fit in an item");
        m_data.large.size = static_cast<std::uint32_t> (size);
        if (size < capacity)
        {
            m_data.large.flags |= HAS_ROOM;
            std::memcpy (static_cast<void*> (getItems<T> () + size), &capacity, sizeof (capacity));
        }
        else
        {
            m_data.large.flags &= static_cast<unsigned char> (~HAS_ROOM);
        }
    }

    template<class T>
    void
    reserveItems (std::size_t capacity, const Allocator& allocator)
    {
        const std::size_t old = getCapacity<T> ();
        if (capacity <= old)
        {
            return;
        }
        checkSize (capacity);
        T* const items = allocateItems<T> (allocator, capacity);
        T* const oldItems = getItems<T> ();
        const std::size_t size = m_data.large.size;
        if (oldItems != nullptr)
        {
            std::memcpy (static_cast<void*> (items), static_cast<const void*> (oldItems), size * sizeof (T));
            deallocateItems (allocator, oldItems, old);
        }
        m_data.large.items = items;
        setSize<T> (size, capacity);
    }

    /**
     * Make room for one more item.
     *
     * @return  the capacity, which the caller passes to setSize () after it
     *          constructs the item.
     */
    template<class T>
    std::size_t
    makeRoom (const Allocator& allocator)
    {
        const std::size_t size = m_data.large.size;
        std::size_t capacity = getCapacity<T> ();
        if (size == capacity)
        {
            checkSize (size + 1);
            capacity = (std::min) (size < 4 ? std::size_t (4) : size * 2, std::size_t (MAX_SIZE));
            reserveItems<T> (capacity, allocator);
        }
        return capacity;
    }

    /** Add a value, which is freed if this throws. */
    BasicJsonValue&
    pushValue (BasicJsonValue value, const Allocator& allocator)
    {
        std::size_t capacity;
        try
        {
            capacity = makeRoom<BasicJsonValue> (allocator);
        }
        catch (...)
        {
            value.destroy (allocator);
            throw;
        }
        const std::size_t size = m_data.large.size;
        BasicJsonValue* const slot = getItems<BasicJsonValue> () + size;
        relocate (slot, value);
        setSize<BasicJsonValue> (size + 1, capacity);
        return *slot;
    }

    /** Add a member with a copy of the key.  The value is freed if this throws. */
    BasicJsonValue&
    addMember (const BasicStringRef<Char>& key, BasicJsonValue value, const Allocator& allocator)
    {
        BasicJsonValue keyValue;
        std::size_t capacity;
        try
        {
            // A copy first, since the key can be in this object.
            keyValue.setString (key, allocator);
            capacity = makeRoom<Member> (allocator);
        }
        catch (...)
        {
            keyValue.destroy (allocator);
            value.destroy (allocator);
            throw;
        }
        return appendMember (keyValue, value, capacity);
    }

    /** Add a null with a key that is a string for this object, and is freed if this throws. */
    BasicJsonValue&
    addNull (BasicJsonValue& keyValue, const Allocator& allocator)
    {
        std::size_t capacity;
        try
        {
            capacity = makeRoom<Member> (allocator);
        }
        catch (...)
        {
            keyValue.destroy (allocator);
            throw;
        }
        BasicJsonValue value;
        return appendMember (keyValue, value, capacity);
    }

    /** Move a member to the end, where makeRoom () made room for it. */
    BasicJsonValue&
    appendMember (BasicJsonValue& keyValue, BasicJsonValue& value, std::size_t capacity) noexcept
    {
        const std::size_t size = m_data.large.size;
        Member* const slot = getItems<Member> () + size;
        relocate (&slot->m_key, keyValue);
        relocate (&slot->m_value, value);
        setSize<Member> (size + 1, capacity);
        return slot->m_value;
    }

    BasicJsonValue*
    findMember (const BasicStringRef<Char>& key) const noexcept
    {
        Member* const members = getItems<Member> ();
        for (std::size_t i = m_data.large.size; i != 0; --i)
        {
            if (members[i - 1].getKey () == key)
            {
                return &members[i - 1].m_value;
            }
        }
        return nullptr;
    }

    /** Remove the items from first to last, and move those after them. */
    template<class T>
    void
    eraseItems (std::size_t first, std::size_t last) noexcept
    {
        const std::size_t capacity = getCapacity<T> ();
        const std::size_t size = m_data.large.size;
        T* const items = getItems<T> ();
        for (std::size_t i = first; i < last; ++i)
        {
            items[i].~T ();
        }
        if (last != size)
        {
            std::memmove (static_cast<void*> (items + first), static_cast<const void*> (items + last),
                          (size - last) * sizeof (T));
        }
        setSize<T> (size - (last - first), capacity);
    }

    /** Remove all members with a key, which can be in one of them. */
    bool
    removeMembers (const BasicStringRef<Char>& key) noexcept
    {
        const std::size_t capacity = getCapacity<Member> ();
        const std::size_t size = m_data.large.size;
        Member* const members = getItems<Member> ();
        std::size_t first = 0;
        while (first < size && members[first].getKey () != key)
        {
            ++first;
        }
        if (first == size)
        {
            return false;
        }
        // The key may be gone once a member is removed or moved.  The first
        // member has the same one, so it is removed last.
        const BasicStringRef<Char> wanted = members[first].getKey ();
        std::size_t kept = first + 1;
        for (std::size_t i = kept; i < size; ++i)
        {
            if (members[i].getKey () == wanted)
            {
                members[i].~Member ();
            }
            else
            {
                if (kept != i)
                {
                    std::memcpy (static_cast<void*> (members + kept), static_cast<const void*> (members + i),
                                 sizeof (Member));
                }
                ++kept;
            }
        }
        setSize<Member> (kept, capacity);
        eraseItems<Member> (first, first + 1);
        return true;
    }

    Data    m_data;
};

/**
 * A member of an object: a key and a value.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  Allocator
 *          the allocator of the values.
 * @since   1.0
 */
template<class Char, class Allocator = std::allocator<char> >
class BasicJsonMember
{
public:
    /**
     * The type of the value.
     *
     * @since   1.0
     */
    typedef BasicJsonValue<Char, Allocator> Value;

    BasicJsonMember (const BasicJsonMember&) = delete;
    BasicJsonMember& operator= (const BasicJsonMember&) = delete;

    /**
     * Get the key.
     *
     * @return  the key.
     * @since   1.0
     */
    BasicStringRef<Char> getKey () const noexcept { return m_key.getText (); }

    /**
     * Get the value.
     *
     * @return  the value.
     * @since   1.0
     */
    Value& getValue () noexcept { return m_value; }

    /**
     * Get the value.
     *
     * @return  the value.
     * @since   1.0
     */
    const Value& getValue () const noexcept { return m_value; }

private:
    // Members are only made in the memory of an object.
    friend class BasicJsonValue<Char, Allocator>;

    ~BasicJsonMember () = default;

    Value   m_key;
    Value   m_value;
};

/**
 * The view of an array, which BasicJsonValue::getArray () returns.  It is
 * valid as long as the value is an array and is not moved.  Copying the view
 * does not copy the array.
 *
 * Functions that add values take the allocator, which must be the one of the
 * values in the array.  Functions that remove values free them only if
 * BasicJsonValue::FREES_MEMORY is true.  Adding or removing values makes
 * references and iterators to the values after them invalid, and adding can
 * make all of them invalid.
 *
 * @tparam  V
 *          a BasicJsonValue, which is const for a view that cannot change the
 *          array.
 * @since   1.0
 */
template<class V>
class BasicJsonArray
{
public:
    /**
     * The type of the values.
     *
     * @since   1.0
     */
    typedef typename std::remove_const<V>::type     Value;

    /**
     * The type of the allocator.
     *
     * @since   1.0
     */
    typedef typename Value::allocator_type          allocator_type;

    /**
     * The type of an iterator, which is a pointer to a value.
     *
     * @since   1.0
     */
    typedef V*  iterator;

    /**
     * Constructor for a view that is const from one that is not.
     *
     * @param   other
     *          the view.
     * @since   1.0
     */
    template<class Other, typename std::enable_if<std::is_same<const Other, V>::value &&
                                                  !std::is_same<Other, V>::value, int>::type = 0>
    BasicJsonArray (const BasicJsonArray<Other>& other) noexcept : m_value (other.m_value) {}

    /**
     * Get the number of values.
     *
     * @return  the number of values.
     * @since   1.0
     */
    std::size_t size () const noexcept { return m_value->m_data.large.size; }

    /**
     * Check if there are no values.
     *
     * @return  whether there are no values.
     * @since   1.0
     */
    bool empty () const noexcept { return size () == 0; }

    /**
     * Get the number of values that fit without more memory.
     *
     * @return  the capacity.
     * @since   1.0
     */
    std::size_t capacity () const noexcept { return m_value->template getCapacity<Value> (); }

    /**
     * Get the first value.
     *
     * @return  the iterator to the first value.
     * @since   1.0
     */
    iterator begin () const noexcept { return m_value->template getItems<Value> (); }

    /**
     * Get the end of the values.
     *
     * @return  the iterator after the last value.
     * @since   1.0
     */
    iterator end () const noexcept { return begin () + size (); }

    /**
     * Get a value, without checking the index.
     *
     * @param   index
     *          the index, which must be smaller than size ().
     * @return  the value.
     * @since   1.0
     */
    V& operator[] (std::size_t index) const noexcept { return begin ()[index]; }

    /**
     * Get the first value.  The array must not be empty.
     *
     * @return  the value.
     * @since   1.0
     */
    V& front () const noexcept { return begin ()[0]; }

    /**
     * Get the last value.  The array must not be empty.
     *
     * @return  the value.
     * @since   1.0
     */
    V& back () const noexcept { return begin ()[size () - 1]; }

    /**
     * Add a value at the end.  The array does not change if this throws, but
     * the value is freed.
     *
     * @param   value
     *          the value, which must use the same allocator.
     * @param   allocator
     *          the allocator of the array.
     * @return  the value in the array.
     * @throws  JsonException
     *          with JsonError::RANGE if the array would have more than
     *          BasicJsonValue::MAX_SIZE values.
     * @since   1.0
     */
    V&
    push_back (Value value, const allocator_type& allocator = allocator_type ()) const
    {
        static_assert (!std::is_const<V>::value, "the array is const");
        return m_value->pushValue (std::move (value), allocator);
    }

    /**
     * Make sure that a number of values fit without more memory.
     *
     * @param   capacity
     *          the number of values.
     * @param   allocator
     *          the allocator of the array.
     * @throws  JsonException
     *          with JsonError::RANGE if the capacity is larger than
     *          BasicJsonValue::MAX_SIZE.
     * @since   1.0
     */
    void
    reserve (std::size_t capacity, const allocator_type& allocator = allocator_type ()) const
    {
        static_assert (!std::is_const<V>::value, "the array is const");
        m_value->template reserveItems<Value> (capacity, allocator);
    }

    /**
     * Remove the last value.  The array must not be empty.
     *
     * @since   1.0
     */
    void
    pop_back () const noexcept
    {
        static_assert (!std::is_const<V>::value, "the array is const");
        m_value->template eraseItems<Value> (size () - 1, size ());
    }

    /**
     * Remove a value.
     *
     * @param   pos
     *          the value.
     * @return  the iterator to the value after it.
     * @since   1.0
     */
    iterator erase (iterator pos) const noexcept { return erase (pos, pos + 1); }

    /**
     * Remove values.
     *
     * @param   first
     *          the first value.
     * @param   last
     *          the end of the values.
     * @return  the iterator to the value after them.
     * @since   1.0
     */
    iterator
    erase (iterator first, iterator last) const noexcept
    {
        static_assert (!std::is_const<V>::value, "the array is const");
        const std::size_t index = static_cast<std::size_t> (first - begin ());
        m_value->template eraseItems<Value> (index, static_cast<std::size_t> (last - begin ()));
        return begin () + index;
    }

    /**
     * Remove all values.  The memory for them is kept.
     *
     * @since   1.0
     */
    void
    clear () const noexcept
    {
        static_assert (!std::is_const<V>::value, "the array is const");
        m_value->template eraseItems<Value> (0, size ());
    }

    /**
     * Compare two arrays with everything in them, as BasicJsonValue does.
     *
     * @param   other
     *          the other array.
     * @return  whether they are equal.
     * @since   1.0
     */
    template<class Other>
    bool operator== (const BasicJsonArray<Other>& other) const { return m_value->equalsArray (*other.m_value); }

    /**
     * Compare two arrays with everything in them, as BasicJsonValue does.
     *
     * @param   other
     *          the other array.
     * @return  whether they are not equal.
     * @since   1.0
     */
    template<class Other>
    bool operator!= (const BasicJsonArray<Other>& other) const { return !m_value->equalsArray (*other.m_value); }

private:
    friend Value;
    template<class Other>
    friend class BasicJsonArray;

    explicit BasicJsonArray (V& value) noexcept : m_value (&value) {}

    V*  m_value;
};

/**
 * The view of an object, which BasicJsonValue::getObject () returns.  It is
 * valid as long as the value is an object and is not moved.  Copying the view
 * does not copy the object.
 *
 * The members are in the order they are added.  A key can be there more than
 * once, as JSON allows, and find () gets the last one.  Finding a key goes
 * through all members, which is fast for the small objects JSON usually has.
 *
 * Functions that add members take the allocator, which must be the one of the
 * values in the object.  Functions that remove members free them only if
 * BasicJsonValue::FREES_MEMORY is true.
 *
 * @tparam  V
 *          a BasicJsonValue, which is const for a view that cannot change the
 *          object.
 * @since   1.0
 */
template<class V>
class BasicJsonObject
{
public:
    /**
     * The type of the values.
     *
     * @since   1.0
     */
    typedef typename std::remove_const<V>::type     Value;

    /**
     * The type of the allocator.
     *
     * @since   1.0
     */
    typedef typename Value::allocator_type          allocator_type;

    /**
     * The type of the members, which is const for a view that is const.
     *
     * @since   1.0
     */
    typedef typename std::conditional<std::is_const<V>::value, const typename Value::Member,
                                      typename Value::Member>::type Member;

    /**
     * The type of an iterator, which is a pointer to a member.
     *
     * @since   1.0
     */
    typedef Member*     iterator;

    /**
     * The type of the keys.
     *
     * @since   1.0
     */
    typedef BasicStringRef<typename Value::char_type>   string_ref_type;

    /**
     * Constructor for a view that is const from one that is not.
     *
     * @param   other
     *          the view.
     * @since   1.0
     */
    template<class Other, typename std::enable_if<std::is_same<const Other, V>::value &&
                                                  !std::is_same<Other, V>::value, int>::type = 0>
    BasicJsonObject (const BasicJsonObject<Other>& other) noexcept : m_value (other.m_value) {}

    /**
     * Get the number of members.
     *
     * @return  the number of members.
     * @since   1.0
     */
    std::size_t size () const noexcept { return m_value->m_data.large.size; }

    /**
     * Check if there are no members.
     *
     * @return  whether there are no members.
     * @since   1.0
     */
    bool empty () const noexcept { return size () == 0; }

    /**
     * Get the number of members that fit without more memory.
     *
     * @return  the capacity.
     * @since   1.0
     */
    std::size_t capacity () const noexcept { return m_value->template getCapacity<typename Value::Member> (); }

    /**
     * Get the first member.
     *
     * @return  the iterator to the first member.
     * @since   1.0
     */
    iterator begin () const noexcept { return m_value->template getItems<typename Value::Member> (); }

    /**
     * Get the end of the members.
     *
     * @return  the iterator after the last member.
     * @since   1.0
     */
    iterator end () const noexcept { return begin () + size (); }

    /**
     * Find the value of a key.
     *
     * @param   key
     *          the key.
     * @return  the value, or nullptr if the object does not have the key.  If
     *          the key is there more than once, this is the last one.
     * @since   1.0
     */
    V* find (const string_ref_type& key) const noexcept { return m_value->findMember (key); }

    /**
     * Get the value of a key.  This does not add the key.
     *
     * @param   key
     *          the key.
     * @return  the value.  If the key is there more than once, this is the
     *          last one.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if the object does not have the key.
     * @since   1.0
     */
    V&
    operator[] (const string_ref_type& key) const
    {
        V* const value = find (key);
        if (value == nullptr)
        {
            throwNotFound (key);
        }
        return *value;
    }

    /**
     * Set the value of a key.  This replaces the value that find () returns,
     * or adds the key at the end.  The object does not change if this throws,
     * but the value is freed.
     *
     * @param   key
     *          the key.
     * @param   value
     *          the new value, which must use the same allocator.
     * @param   allocator
     *          the allocator of the object.
     * @return  the value in the object.
     * @throws  JsonException
     *          with JsonError::RANGE if the object would have more than
     *          BasicJsonValue::MAX_SIZE members.
     * @since   1.0
     */
    V&
    set (const string_ref_type& key, Value value, const allocator_type& allocator = allocator_type ()) const
    {
        static_assert (!std::is_const<V>::value, "the object is const");
        V* const old = find (key);
        if (old == nullptr)
        {
            return add (key, std::move (value), allocator);
        }
        *old = std::move (value);
        return *old;
    }

    /**
     * Add a member at the end.  This is faster than set (), but does not check
     * if the key is already there.  The object does not change if this throws,
     * but the value is freed.
     *
     * @param   key
     *          the key, which is copied.
     * @param   value
     *          the value, which must use the same allocator.
     * @param   allocator
     *          the allocator of the object.
     * @return  the value in the object.
     * @throws  JsonException
     *          with JsonError::RANGE if the object would have more than
     *          BasicJsonValue::MAX_SIZE members.
     * @since   1.0
     */
    V&
    add (const string_ref_type& key, Value value, const allocator_type& allocator = allocator_type ()) const
    {
        static_assert (!std::is_const<V>::value, "the object is const");
        return m_value->addMember (key, std::move (value), allocator);
    }

    /**
     * Make sure that a number of members fit without more memory.
     *
     * @param   capacity
     *          the number of members.
     * @param   allocator
     *          the allocator of the object.
     * @throws  JsonException
     *          with JsonError::RANGE if the capacity is larger than
     *          BasicJsonValue::MAX_SIZE.
     * @since   1.0
     */
    void
    reserve (std::size_t capacity, const allocator_type& allocator = allocator_type ()) const
    {
        static_assert (!std::is_const<V>::value, "the object is const");
        m_value->template reserveItems<typename Value::Member> (capacity, allocator);
    }

    /**
     * Remove a key and its value.
     *
     * @param   key
     *          the key.
     * @return  whether the key was there.  All members with it are removed.
     * @since   1.0
     */
    bool
    remove (const string_ref_type& key) const
    {
        static_assert (!std::is_const<V>::value, "the object is const");
        return m_value->removeMembers (key);
    }

    /**
     * Remove a member.
     *
     * @param   pos
     *          the member.
     * @return  the iterator to the member after it.
     * @since   1.0
     */
    iterator
    erase (iterator pos) const noexcept
    {
        static_assert (!std::is_const<V>::value, "the object is const");
        const std::size_t index = static_cast<std::size_t> (pos - begin ());
        m_value->template eraseItems<typename Value::Member> (index, index + 1);
        return begin () + index;
    }

    /**
     * Remove all members.  The memory for them is kept.
     *
     * @since   1.0
     */
    void
    clear () const noexcept
    {
        static_assert (!std::is_const<V>::value, "the object is const");
        m_value->template eraseItems<typename Value::Member> (0, size ());
    }

    /**
     * Compare two objects with everything in them, as BasicJsonValue does.
     *
     * @param   other
     *          the other object.
     * @return  whether they are equal.
     * @since   1.0
     */
    template<class Other>
    bool operator== (const BasicJsonObject<Other>& other) const { return m_value->equalsObject (*other.m_value); }

    /**
     * Compare two objects with everything in them, as BasicJsonValue does.
     *
     * @param   other
     *          the other object.
     * @return  whether they are not equal.
     * @since   1.0
     */
    template<class Other>
    bool operator!= (const BasicJsonObject<Other>& other) const { return !m_value->equalsObject (*other.m_value); }

private:
    friend Value;
    template<class Other>
    friend class BasicJsonObject;

    explicit BasicJsonObject (V& value) noexcept : m_value (&value) {}

    [[noreturn]] static void
    throwNotFound (const string_ref_type& key)
    {
        // Keys that are long or not ASCII are not shown completely.
        char text[64];
        std::size_t size = 0;
        for (; size < key.size () && size < sizeof (text) - 1; ++size)
        {
            const typename Value::char_type ch = key.data ()[size];
            text[size] = ch >= ' ' && ch < 0x7f ? static_cast<char> (ch) : '?';
        }
        text[size] = '\0';

        char msg[128];
        std::snprintf (msg, sizeof (msg), "the object does not have the key \"%s\"", text);
        throw JsonException (JsonError::NOT_FOUND, msg);
    }

    V*  m_value;
};

template<class Char, class Allocator>
const bool BasicJsonValue<Char, Allocator>::FREES_MEMORY;

template<class Char, class Allocator>
const std::size_t BasicJsonValue<Char, Allocator>::MAX_SIZE;

/**
 * A JSON value with UTF-8 strings and std::allocator.
 *
 * @since   1.0
 */
typedef BasicJsonValue<char>        JsonValue;

/**
 * The view of an array of a JsonValue.
 *
 * @since   1.0
 */
typedef JsonValue::Array            JsonArray;

/**
 * The view of an object of a JsonValue.
 *
 * @since   1.0
 */
typedef JsonValue::Object           JsonObject;

/**
 * A JSON value with UTF-16 strings and std::allocator.
 *
 * @since   1.0
 */
typedef BasicJsonValue<char16_t>    Utf16JsonValue;

/**
 * The view of an array of a Utf16JsonValue.
 *
 * @since   1.0
 */
typedef Utf16JsonValue::Array       Utf16JsonArray;

/**
 * The view of an object of a Utf16JsonValue.
 *
 * @since   1.0
 */
typedef Utf16JsonValue::Object      Utf16JsonObject;

static_assert (sizeof (JsonValue) == 16 && sizeof (Utf16JsonValue) == 16, "a value must be 16 bytes");
static_assert (sizeof (JsonValue::Member) == 2 * sizeof (JsonValue), "a member must be two values");

}   // namespace cookjson

#endif  // COOKJSON_VALUE_H
