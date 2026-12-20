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
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include <cookjson.h>

// [source]
/** Reads JSON that is in several strings. */
class PiecesSource
{
public:
    explicit PiecesSource (std::vector<std::string> pieces)
    : m_pieces (std::move (pieces)),
      m_next (0)
    {
    }

    bool
    read (const char*& begin, const char*& end)
    {
        if (m_next == m_pieces.size ())
        {
            return false;
        }
        const std::string& piece = m_pieces[m_next++];
        begin = piece.data ();
        end = begin + piece.size ();
        return true;
    }

private:
    std::vector<std::string>    m_pieces;
    std::size_t                 m_next;
};
// [source end]

// [main]
int
main ()
{
    PiecesSource source ({ "[ \"hel", "lo\", 12", "", "34 ]" });
    cookjson::JsonReader<PiecesSource> reader (source);

    reader.next ();     // START_ARRAY
    reader.next ();
    std::string text;
    reader.getString (text);
    reader.next ();
    std::cout << text << ' ' << reader.getInt<int> () << '\n';
    return 0;
}
// [main end]
