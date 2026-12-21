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
#include <vector>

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
class BasicJsonObject;

template<class Output, class Allocator>
class JsonWriter;

/**
 * A JSON value in memory: null, a boolean, a number, a string, an array or an
 * object.
 *
 * This is a normal value.  A copy has its own content, and a value that was
 * moved from is null.  Functions that do not fit the type, such as getInt ()
 * of a string, throw a JsonException with JsonError::STATE.
 *
 * Numbers are stored as a 64-bit integer, or as the closest double if they do
 * not fit in one.
 *
 * Only strings, arrays and objects that are created with an allocator use it,
 * and they keep a copy of it.  Short strings need no memory.  Moving a value
 * also moves its memory, so it still needs the same allocator.
 *
 * Copying and destroying a value calls a function for each level of arrays and
 * objects.  A value cannot be moved into an array or object inside of it.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  Allocator
 *          a standard allocator for any type.  It is rebound as needed.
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
     * The type of the strings returned by getString ().
     *
     * @since   1.0
     */
    typedef BasicStringRef<Char>    string_ref_type;

    /**
     * The type of an array: a std::vector of values.
     *
     * @since   1.0
     */
    typedef std::vector<BasicJsonValue, RebindAllocator<BasicJsonValue> >   Array;

    /**
     * The type of an object.
     *
     * @since   1.0
     */
    typedef BasicJsonObject<Char, Allocator>    Object;

    /**
     * Constructor for null.
     *
     * @since   1.0
     */
    BasicJsonValue () noexcept
    {
        // All of it, since moving a value copies all of it.
        m_data.large.kind = KIND_NULL;
        m_data.large.intValue = 0;
    }

    /**
     * Constructor for null.
     *
     * @since   1.0
     */
    BasicJsonValue (std::nullptr_t) noexcept
    {
        // All of it, since moving a value copies all of it.
        m_data.large.kind = KIND_NULL;
        m_data.large.intValue = 0;
    }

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
    BasicJsonValue (T value) noexcept { m_data.large.kind = value ? KIND_TRUE : KIND_FALSE; }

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
            m_data.large.kind = KIND_UINT;
            m_data.large.uintValue = static_cast<std::uint64_t> (value);
        }
        else
        {
            m_data.large.kind = KIND_INT;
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
        m_data.large.kind = KIND_DOUBLE;
        m_data.large.doubleValue = static_cast<double> (value);
    }

    /**
     * Constructor for a string.
     *
     * @param   text
     *          the text, which is copied.
     * @param   allocator
     *          the allocator for the copy.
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
     * @since   1.0
     */
    BasicJsonValue (const Char* text, const Allocator& allocator = Allocator ())
    {
        setString (BasicStringRef<Char> (text), allocator);
    }

    /**
     * Not available, since null and numbers have no allocator.  0 would be a
     * const Char*.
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
     * @since   1.0
     */
    template<class Traits, class StringAllocator>
    BasicJsonValue (const std::basic_string<Char, Traits, StringAllocator>& text,
                    const Allocator& allocator = Allocator ())
    {
        setString (BasicStringRef<Char> (text.data (), text.size ()), allocator);
    }

    /**
     * Copy a value and everything in it.
     *
     * @param   other
     *          the value to copy.
     * @since   1.0
     */
    BasicJsonValue (const BasicJsonValue& other)
    {
        switch (other.m_data.large.kind)
        {
            case KIND_STRING:
                setString (other.getText (), getCopyAllocator (other.m_data.large.string->allocator));
                break;
            case KIND_ARRAY:
                m_data.large.array = create<Array> (getCopyAllocator (other.m_data.large.array->allocator),
                                                    other.m_data.large.array->content);
                m_data.large.kind = KIND_ARRAY;
                break;
            case KIND_OBJECT:
                m_data.large.object = create<Object> (getCopyAllocator (other.m_data.large.object->allocator),
                                                      other.m_data.large.object->content);
                m_data.large.kind = KIND_OBJECT;
                break;
            default:
                m_data = other.m_data;
                break;
        }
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
        other.m_data.large.kind = KIND_NULL;
    }

    /**
     * Destructor.
     *
     * @since   1.0
     */
    ~BasicJsonValue ()
    {
        if (m_data.large.kind >= KIND_STRING)
        {
            destroy ();
        }
    }

    /**
     * Copy a value and everything in it.
     *
     * @param   other
     *          the value to copy.
     * @return  this value.
     * @since   1.0
     */
    BasicJsonValue&
    operator= (const BasicJsonValue& other)
    {
        BasicJsonValue copy (other);
        swap (copy);
        return *this;
    }

    /**
     * Move a value.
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
     * Create an empty array.  Add values to getArray ().
     *
     * @param   allocator
     *          the allocator for the array.
     * @return  the array.
     * @since   1.0
     */
    static BasicJsonValue
    createArray (const Allocator& allocator = Allocator ())
    {
        BasicJsonValue value;
        const RebindAllocator<BasicJsonValue> arrayAllocator (allocator);
        value.m_data.large.array = create<Array> (allocator, arrayAllocator);
        value.m_data.large.kind = KIND_ARRAY;
        return value;
    }

    /**
     * Create an empty object.  Add values to getObject ().
     *
     * @param   allocator
     *          the allocator for the object.
     * @return  the object.
     * @since   1.0
     */
    static BasicJsonValue
    createObject (const Allocator& allocator = Allocator ())
    {
        BasicJsonValue value;
        value.m_data.large.object = create<Object> (allocator, allocator);
        value.m_data.large.kind = KIND_OBJECT;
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
     * @return  the array, with its values.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an array.
     * @since   1.0
     */
    Array&
    getArray ()
    {
        if (!isArray ())
        {
            throwTypeError ("getArray ()");
        }
        return m_data.large.array->content;
    }

    /**
     * Get an array.
     *
     * @return  the array, with its values.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an array.
     * @since   1.0
     */
    const Array& getArray () const { return const_cast<BasicJsonValue*> (this)->getArray (); }

    /**
     * Get an object.
     *
     * @return  the object, with its members.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    Object&
    getObject ()
    {
        if (!isObject ())
        {
            throwTypeError ("getObject ()");
        }
        return m_data.large.object->content;
    }

    /**
     * Get an object.
     *
     * @return  the object, with its members.
     * @throws  JsonException
     *          with JsonError::STATE if this is not an object.
     * @since   1.0
     */
    const Object& getObject () const { return const_cast<BasicJsonValue*> (this)->getObject (); }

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
        if (isArray ())
        {
            return m_data.large.array->content.size ();
        }
        if (!isObject ())
        {
            throwTypeError ("size ()");
        }
        return m_data.large.object->content.size ();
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
        Array& array = getArray ();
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
     * Nothing is changed if this throws a JsonException.
     *
     * @param   pointer
     *          the pointer.
     * @param   allocator
     *          the allocator for the objects and arrays that are created.
     *          Keys use the allocator of their object.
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
        // Create the rest.
        while (pos != pointer.end ())
        {
            const Char* const begin = pos + 1;
            pos = std::find (begin, pointer.end (), static_cast<Char> ('/'));
            value = &value->createPart (begin, pos, allocator);
        }
        return *value;
    }

    /**
     * Set a value in this one with a JSON Pointer (RFC 6901), and create the
     * objects and arrays on the way to it as createPointer () does.
     *
     * Nothing is changed if this throws a JsonException.
     *
     * @param   pointer
     *          the pointer.
     * @param   value
     *          the new value.
     * @param   allocator
     *          the allocator for the objects and arrays that are created.
     * @return  the value in this one.
     * @throws  JsonException
     *          in the same cases as createPointer ().
     * @since   1.0
     */
    BasicJsonValue&
    setPointer (const BasicStringRef<Char>& pointer, BasicJsonValue value, const Allocator& allocator = Allocator ())
    {
        BasicJsonValue& target = createPointer (pointer, allocator);
        target = std::move (value);
        return target;
    }

    /**
     * Remove a value from this one with a JSON Pointer (RFC 6901).
     *
     * A key is removed from an object as BasicJsonObject::remove () does, so
     * all members with it are removed.  The values after an element of an
     * array move to the front.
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
            std::basic_string<Char> buffer;
            return parent->getObject ().remove (getPartKey (last + 1, pointer.end (), buffer));
        }
        if (!parent->isArray ())
        {
            return false;
        }
        Array& array = parent->getArray ();
        const std::size_t index = getIndex (last + 1, pointer.end (), array.size ());
        if (index >= array.size ())
        {
            return false;
        }
        array.erase (array.begin () + static_cast<std::ptrdiff_t> (index));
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

    /** The start of the memory of a long string.  The text follows it. */
    struct LongString
    {
        LongString (std::size_t length, const Allocator& alloc) : size (length), allocator (alloc) {}

        std::size_t size;
        Allocator   allocator;      // rebinding it needs the complete LongString
    };

    /**
     * The memory of an array or object.  It has its own copy of the allocator,
     * since assigning to the content can change the one in there.
     */
    template<class T>
    struct Owned
    {
        template<class Arg>
        Owned (const Arg& arg, const Allocator& alloc) : content (arg), allocator (alloc) {}

        T           content;
        Allocator   allocator;
    };

    struct Large
    {
        Kind    kind;
        union
        {
            std::int64_t    intValue;
            std::uint64_t   uintValue;
            double          doubleValue;
            LongString*     string;
            Owned<Array>*   array;
            Owned<Object>*  object;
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

    /** Find the value for a part of a JSON Pointer that is valid. */
    BasicJsonValue*
    findPart (const Char* pos, const Char* end)
    {
        if (isObject ())
        {
            Object& object = getObject ();
            if (std::find (pos, end, static_cast<Char> ('~')) == end)
            {
                return object.find (BasicStringRef<Char> (pos, static_cast<std::size_t> (end - pos)));
            }
            BasicJsonValue* value = nullptr;
            for (auto& member : object)
            {
                if (isPart (member.getKey (), pos, end))
                {
                    value = &member.getValue ();
                }
            }
            return value;
        }
        if (!isArray ())
        {
            return nullptr;
        }
        Array& array = getArray ();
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

    /** Get the key of a part of a JSON Pointer that is valid. */
    static BasicStringRef<Char>
    getPartKey (const Char* pos, const Char* end, std::basic_string<Char>& buffer)
    {
        if (std::find (pos, end, static_cast<Char> ('~')) == end)
        {
            return BasicStringRef<Char> (pos, static_cast<std::size_t> (end - pos));
        }
        for (; pos != end; ++pos)
        {
            if (*pos == '~')
            {
                buffer.push_back (*++pos == '0' ? '~' : '/');
            }
            else
            {
                buffer.push_back (*pos);
            }
        }
        return BasicStringRef<Char> (buffer.data (), buffer.size ());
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
        Array& array = getArray ();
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
            *this = array ? createArray (allocator) : createObject (allocator);
        }
        if (isObject ())
        {
            std::basic_string<Char> buffer;
            return getObject ().add (getPartKey (pos, end, buffer), BasicJsonValue ());
        }
        Array& array = getArray ();
        array.push_back (BasicJsonValue ());
        return array.back ();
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
                return getArray () == other.getArray ();
            case JsonType::OBJECT:
                return getObject () == other.getObject ();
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

    template<class AnyAllocator>
    static Allocator
    getCopyAllocator (const AnyAllocator& allocator)
    {
        return std::allocator_traits<Allocator>::select_on_container_copy_construction (Allocator (allocator));
    }

    /** Create an array or object. */
    template<class T, class Arg>
    static Owned<T>*
    create (const Allocator& allocator, const Arg& arg)
    {
        typedef std::allocator_traits<RebindAllocator<Owned<T> > > Traits;
        static_assert (std::is_pointer<typename Traits::pointer>::value, "the allocator must return normal pointers");

        RebindAllocator<Owned<T> > rebound (allocator);
        Owned<T>* owned = Traits::allocate (rebound, 1);
        try
        {
            ::new (static_cast<void*> (owned)) Owned<T> (arg, allocator);
        }
        catch (...)
        {
            Traits::deallocate (rebound, owned, 1);
            throw;
        }
        return owned;
    }

    template<class T>
    static void
    destroy (Owned<T>* owned)
    {
        RebindAllocator<Owned<T> > rebound (owned->allocator);
        owned->~Owned ();
        std::allocator_traits<RebindAllocator<Owned<T> > >::deallocate (rebound, owned, 1);
    }

    void
    destroy ()
    {
        if (m_data.large.kind == KIND_STRING)
        {
            LongString* string = m_data.large.string;
            RebindAllocator<LongString> allocator (string->allocator);
            const std::size_t count = getLongStringCount (string->size);
            string->~LongString ();
            std::allocator_traits<RebindAllocator<LongString> >::deallocate (allocator, string, count);
        }
        else if (m_data.large.kind == KIND_ARRAY)
        {
            destroy (m_data.large.array);
        }
        else
        {
            destroy (m_data.large.object);
        }
    }

    /** How many LongStrings have the size of one with its text. */
    static std::size_t
    getLongStringCount (std::size_t size)
    {
        return 1 + (size * sizeof (Char) + sizeof (LongString) - 1) / sizeof (LongString);
    }

    /** Set the string of a value that has no memory. */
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
        typedef std::allocator_traits<RebindAllocator<LongString> > Traits;
        static_assert (std::is_pointer<typename Traits::pointer>::value, "the allocator must return normal pointers");

        RebindAllocator<LongString> rebound (allocator);
        LongString* string = Traits::allocate (rebound, getLongStringCount (text.size ()));
        ::new (static_cast<void*> (string)) LongString (text.size (), allocator);
        std::memcpy (static_cast<void*> (string + 1), text.data (), text.size () * sizeof (Char));
        m_data.large.string = string;
        m_data.large.kind = KIND_STRING;
    }

    string_ref_type
    getText () const
    {
        if (m_data.large.kind == KIND_SHORT_STRING)
        {
            return string_ref_type (m_data.small.text, m_data.small.size);
        }
        const LongString* string = m_data.large.string;
        return string_ref_type (reinterpret_cast<const Char*> (string + 1), string->size);
    }

    Data    m_data;
};

/**
 * A key and its value in an object.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  Allocator
 *          a standard allocator for any type.  It is rebound as needed.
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

    /**
     * Constructor.
     *
     * @param   key
     *          the key, which is copied.
     * @param   value
     *          the value.
     * @param   allocator
     *          the allocator for the key.
     * @since   1.0
     */
    BasicJsonMember (const BasicStringRef<Char>& key, Value value, const Allocator& allocator)
    : m_key (key, allocator),
      m_value (std::move (value))
    {
    }

    /**
     * Get the key.
     *
     * @return  the key, which is valid until the object is changed.  It is
     *          empty for a member that was moved from.
     * @since   1.0
     */
    BasicStringRef<Char>
    getKey () const
    {
        return m_key.isString () ? m_key.getString () : BasicStringRef<Char> ();
    }

    /**
     * Get the value.
     *
     * @return  the value.
     * @since   1.0
     */
    Value& getValue () { return m_value; }

    /**
     * Get the value.
     *
     * @return  the value.
     * @since   1.0
     */
    const Value& getValue () const { return m_value; }

private:
    Value   m_key;
    Value   m_value;
};

/**
 * A JSON object in memory.  The members stay in the order in which they are
 * added.
 *
 * Finding a key compares it with the others, starting from the last one.
 *
 * @tparam  Char
 *          char for UTF-8, or char16_t for UTF-16.
 * @tparam  Allocator
 *          a standard allocator for any type.  It is rebound as needed.
 * @since   1.0
 */
template<class Char, class Allocator = std::allocator<char> >
class BasicJsonObject
{
public:
    /**
     * The type of the values.
     *
     * @since   1.0
     */
    typedef BasicJsonValue<Char, Allocator>     Value;

    /**
     * The type of a key and its value.
     *
     * @since   1.0
     */
    typedef BasicJsonMember<Char, Allocator>    Member;

private:
    typedef std::vector<Member, typename std::allocator_traits<Allocator>::template rebind_alloc<Member> > Members;

public:
    /**
     * The type of an iterator to go through the members.
     *
     * @since   1.0
     */
    typedef typename Members::iterator          iterator;

    /**
     * The type of an iterator to go through members that are const.
     *
     * @since   1.0
     */
    typedef typename Members::const_iterator    const_iterator;

    /**
     * Constructor for an empty object.
     *
     * @param   allocator
     *          the allocator for the members and their keys.
     * @since   1.0
     */
    explicit BasicJsonObject (const Allocator& allocator = Allocator ())
    : m_members (typename Members::allocator_type (allocator))
    {
    }

    /**
     * Get the allocator.
     *
     * @return  a copy of the allocator.
     * @since   1.0
     */
    Allocator getAllocator () const { return Allocator (m_members.get_allocator ()); }

    /**
     * Get the number of members.
     *
     * @return  the number of members.
     * @since   1.0
     */
    std::size_t size () const { return m_members.size (); }

    /**
     * Check if the object is empty.
     *
     * @return  whether there are no members.
     * @since   1.0
     */
    bool empty () const { return m_members.empty (); }

    /**
     * Get the start of the members.
     *
     * @return  the first member.
     * @since   1.0
     */
    iterator begin () { return m_members.begin (); }

    /**
     * Get the end of the members.
     *
     * @return  the position after the last member.
     * @since   1.0
     */
    iterator end () { return m_members.end (); }

    /**
     * Get the start of the members.
     *
     * @return  the first member.
     * @since   1.0
     */
    const_iterator begin () const { return m_members.begin (); }

    /**
     * Get the end of the members.
     *
     * @return  the position after the last member.
     * @since   1.0
     */
    const_iterator end () const { return m_members.end (); }

    /**
     * Find a value.
     *
     * @param   key
     *          the key.
     * @return  the value, or nullptr if there is none.  If the key is there
     *          more than once, this is the last one.
     * @since   1.0
     */
    Value*
    find (const BasicStringRef<Char>& key)
    {
        for (std::size_t i = m_members.size (); i != 0; --i)
        {
            if (m_members[i - 1].getKey () == key)
            {
                return &m_members[i - 1].getValue ();
            }
        }
        return nullptr;
    }

    /**
     * Find a value.
     *
     * @param   key
     *          the key.
     * @return  the value, or nullptr if there is none.  If the key is there
     *          more than once, this is the last one.
     * @since   1.0
     */
    const Value*
    find (const BasicStringRef<Char>& key) const
    {
        return const_cast<BasicJsonObject*> (this)->find (key);
    }

    /**
     * Get a value.  This does not add the key.
     *
     * @param   key
     *          the key.
     * @return  the value.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if there is none.
     * @since   1.0
     */
    Value&
    operator[] (const BasicStringRef<Char>& key)
    {
        Value* value = find (key);
        if (value == nullptr)
        {
            throwNotFound (key);
        }
        return *value;
    }

    /**
     * Get a value.  This does not add the key.
     *
     * @param   key
     *          the key.
     * @return  the value.
     * @throws  JsonException
     *          with JsonError::NOT_FOUND if there is none.
     * @since   1.0
     */
    const Value&
    operator[] (const BasicStringRef<Char>& key) const
    {
        return const_cast<BasicJsonObject&> (*this)[key];
    }

    /**
     * Set the value of a key.  This replaces the value that find () returns,
     * or adds the key at the end.
     *
     * @param   key
     *          the key.
     * @param   value
     *          the new value.
     * @return  the value in the object.
     * @since   1.0
     */
    Value&
    set (const BasicStringRef<Char>& key, Value value)
    {
        Value* old = find (key);
        if (old == nullptr)
        {
            return add (key, std::move (value));
        }
        *old = std::move (value);
        return *old;
    }

    /**
     * Add a member at the end.  This is faster than set (), but does not check
     * if the key is already there.
     *
     * @param   key
     *          the key.
     * @param   value
     *          the value.
     * @return  the value in the object.
     * @since   1.0
     */
    Value&
    add (const BasicStringRef<Char>& key, Value value)
    {
        m_members.push_back (Member (key, std::move (value), getAllocator ()));
        return m_members.back ().getValue ();
    }

    /**
     * Add members at the end, without checking if their keys are already there.
     * As for a std::vector, they must not be members of this object.
     *
     * @tparam  Iterator
     *          an iterator for members.  A std::move_iterator moves them.
     * @param   first
     *          the first member.
     * @param   last
     *          the end of the members.
     * @since   1.0
     */
    template<class Iterator>
    void addAll (Iterator first, Iterator last) { m_members.insert (m_members.end (), first, last); }

    /**
     * Remove a key and its value.
     *
     * @param   key
     *          the key.
     * @return  whether the key was there.  All members with it are removed.
     * @since   1.0
     */
    bool
    remove (const BasicStringRef<Char>& key)
    {
        // The key can be in a member.
        const Value copy (key, getAllocator ());
        const std::size_t size = m_members.size ();
        std::size_t kept = 0;
        for (std::size_t i = 0; i < size; ++i)
        {
            if (m_members[i].getKey () != copy.getString ())
            {
                if (kept != i)
                {
                    m_members[kept] = std::move (m_members[i]);
                }
                ++kept;
            }
        }
        m_members.erase (m_members.begin () + static_cast<std::ptrdiff_t> (kept), m_members.end ());
        return kept != size;
    }

    /**
     * Remove all members.
     *
     * @since   1.0
     */
    void clear () { m_members.clear (); }

    /**
     * Compare two objects with everything in them.
     *
     * The order of the members does not matter, except for those with the same
     * key.  Comparing is faster if the order is the same.
     *
     * @param   a
     *          an object.
     * @param   b
     *          the other object.
     * @return  whether they are equal.
     * @since   1.0
     */
    friend bool operator== (const BasicJsonObject& a, const BasicJsonObject& b) { return a.equals (b); }

    /**
     * Compare two objects with everything in them.
     *
     * @param   a
     *          an object.
     * @param   b
     *          the other object.
     * @return  whether they are not equal.
     * @since   1.0
     */
    friend bool operator!= (const BasicJsonObject& a, const BasicJsonObject& b) { return !a.equals (b); }

private:
    typedef std::vector<const Member*>  SortedMembers;

    bool
    equals (const BasicJsonObject& other) const
    {
        const std::size_t size = m_members.size ();
        if (size != other.m_members.size ())
        {
            return false;
        }
        std::size_t start = 0;
        for (; start < size && m_members[start].getKey () == other.m_members[start].getKey (); ++start)
        {
            if (m_members[start].getValue () != other.m_members[start].getValue ())
            {
                return false;
            }
        }
        if (start == size)
        {
            return true;
        }

        // The rest has another order.
        const SortedMembers sorted = sort (start);
        const SortedMembers otherSorted = other.sort (start);
        for (std::size_t i = 0; i < sorted.size (); ++i)
        {
            if (sorted[i]->getKey () != otherSorted[i]->getKey () ||
                sorted[i]->getValue () != otherSorted[i]->getValue ())
            {
                return false;
            }
        }
        return true;
    }

    /** Sort the members by key, and those with the same key by position. */
    SortedMembers
    sort (std::size_t start) const
    {
        SortedMembers sorted;
        sorted.reserve (m_members.size () - start);
        for (std::size_t i = start; i < m_members.size (); ++i)
        {
            sorted.push_back (&m_members[i]);
        }
        std::sort (sorted.begin (), sorted.end (), [] (const Member* a, const Member* b)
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
        return sorted;
    }

    [[noreturn]] static void
    throwNotFound (const BasicStringRef<Char>& key)
    {
        // Keys that are long or not ASCII are not shown completely.
        char text[64];
        std::size_t size = 0;
        for (; size < key.size () && size < sizeof (text) - 1; ++size)
        {
            const Char ch = key.data ()[size];
            text[size] = ch >= ' ' && ch < 0x7f ? static_cast<char> (ch) : '?';
        }
        text[size] = '\0';

        char msg[128];
        std::snprintf (msg, sizeof (msg), "the object does not have the key \"%s\"", text);
        throw JsonException (JsonError::NOT_FOUND, msg);
    }

    Members m_members;
};

/**
 * A value with UTF-8 strings.
 *
 * @since   1.0
 */
typedef BasicJsonValue<char>        JsonValue;

/**
 * An array of values with UTF-8 strings.
 *
 * @since   1.0
 */
typedef JsonValue::Array            JsonArray;

/**
 * An object with UTF-8 strings.
 *
 * @since   1.0
 */
typedef BasicJsonObject<char>       JsonObject;

/**
 * A value with UTF-16 strings.
 *
 * @since   1.0
 */
typedef BasicJsonValue<char16_t>    Utf16JsonValue;

/**
 * An array of values with UTF-16 strings.
 *
 * @since   1.0
 */
typedef Utf16JsonValue::Array       Utf16JsonArray;

/**
 * An object with UTF-16 strings.
 *
 * @since   1.0
 */
typedef BasicJsonObject<char16_t>   Utf16JsonObject;

}   // namespace cookjson

#endif  // COOKJSON_VALUE_H
