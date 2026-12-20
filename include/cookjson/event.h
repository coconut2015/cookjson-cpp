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
#ifndef COOKJSON_EVENT_H
#define COOKJSON_EVENT_H

namespace cookjson
{

/**
 * The events of a reader.
 *
 * @since   1.0
 */
enum class Event
{
    NONE,           ///< next () has not been called, it failed, or finish () was called
    START_OBJECT,   ///< {
    END_OBJECT,     ///< }
    START_ARRAY,    ///< [
    END_ARRAY,      ///< ]
    KEY_NAME,       ///< the name in a name / value pair
    VALUE_STRING,   ///< a string value
    VALUE_NUMBER,   ///< a number value
    VALUE_TRUE,     ///< true
    VALUE_FALSE,    ///< false
    VALUE_NULL      ///< null
};

/**
 * Get the name of an event.
 *
 * @param   event
 *          the event.
 * @return  the name of the event, such as "START_OBJECT".
 * @since   1.0
 */
inline const char*
getEventName (Event event)
{
    switch (event)
    {
        case Event::NONE:           return "NONE";
        case Event::START_OBJECT:   return "START_OBJECT";
        case Event::END_OBJECT:     return "END_OBJECT";
        case Event::START_ARRAY:    return "START_ARRAY";
        case Event::END_ARRAY:      return "END_ARRAY";
        case Event::KEY_NAME:       return "KEY_NAME";
        case Event::VALUE_STRING:   return "VALUE_STRING";
        case Event::VALUE_NUMBER:   return "VALUE_NUMBER";
        case Event::VALUE_TRUE:     return "VALUE_TRUE";
        case Event::VALUE_FALSE:    return "VALUE_FALSE";
        case Event::VALUE_NULL:     return "VALUE_NULL";
    }
    return "UNKNOWN";
}

}   // namespace cookjson

#endif  // COOKJSON_EVENT_H
