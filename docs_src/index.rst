cookjson-cpp
============

cookjson-cpp is a pull parser for JSON in C++11, which can also build a tree of values (a
DOM). Your code asks for the next
event, and reads strings and numbers when it wants them:

.. code-block:: cpp

   #include <cookjson.h>

   cookjson::MemorySource source ("{ \"id\": 12 }");
   cookjson::JsonParser<cookjson::MemorySource> parser (source);

   while (parser.hasNext ())
   {
       if (parser.next () == cookjson::Event::VALUE_NUMBER)
       {
           int id = parser.getInt<int> ();
       }
   }

**You call the parser.**
   There is no handler to write. A nested object is a function call, and what you
   have read so far is in local variables.

**Values in memory when you want them.**
   ``parseJson ()`` reads a whole document, and ``readValue ()`` any part of one. See
   :doc:`guide/dom`.

**Headers only.**
   There is nothing to link, and no dependency other than the standard library.

**UTF-8 and UTF-16.**
   Both are parsed directly, without converting one to the other.

**Exact numbers.**
   ``getDouble ()`` always gives the closest ``double``, and ``getInt ()`` never
   truncates.

**Little memory.**
   The parser does not keep the document. Strings are only copied if they have escapes or are
   split between two reads, and the memory for that comes from your allocator.

**Fast.**
   The parser is faster than RapidJSON on most documents. See :doc:`reference/performance`.

What it does not do
-------------------

cookjson-cpp does not write JSON.

Status
------

The documentation is for version |version|, which is in development. There is
no release yet.

cookjson-cpp is licensed under the `Apache License 2.0
<https://www.apache.org/licenses/LICENSE-2.0>`__.

.. toctree::
   :maxdepth: 2
   :caption: Getting Started
   :hidden:

   getting-started/installation
   getting-started/quick-start

.. toctree::
   :maxdepth: 2
   :caption: Guide
   :hidden:

   guide/events
   guide/nested
   guide/dom
   guide/strings
   guide/numbers
   guide/sources
   guide/utf-16
   guide/errors
   guide/allocators

.. toctree::
   :maxdepth: 2
   :caption: API Reference
   :hidden:

   reference/parser
   reference/value
   reference/sources
   reference/strings
   reference/events

.. toctree::
   :maxdepth: 2
   :caption: More
   :hidden:

   reference/json
   reference/performance

.. toctree::
   :maxdepth: 1
   :caption: Project
   :hidden:

   GitHub repository <https://github.com/coconut2015/cookjson-cpp>

For AI tools
------------

The documentation is also there as plain text, with the same content:

- `llms.txt <https://coconut2015.github.io/cookjson-cpp/llms.txt>`__ has a summary, the
  rules to know, and a list of the pages.
- `llms-full.txt <https://coconut2015.github.io/cookjson-cpp/llms-full.txt>`__ has all pages
  in one file.
- Each page has a text version. Replace ``.html`` with ``.txt`` in its address.

Where to go next
----------------

- New here? Start with :doc:`getting-started/installation` and the
  :doc:`getting-started/quick-start`.
- Reading objects inside of objects? See :doc:`guide/nested`.
- Need the whole document in memory? See :doc:`guide/dom`.
- Looking something up? See :doc:`reference/parser`.
