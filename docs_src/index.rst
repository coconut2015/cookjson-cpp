cookjson-cpp
============

cookjson-cpp reads and writes JSON in C++11. It can read a document into memory, as a tree of
values (a DOM):

.. code-block:: cpp

   #include <cookjson.h>

   cookjson::JsonValue root = cookjson::parseJson ("{ \"items\": [ { \"id\": 12 } ] }");
   int id = root["items"][0]["id"].getInt<int> ();

It also has a pull parser, ``JsonReader``, which does not keep the document. Your code asks for
the next event, and reads strings and numbers when it wants them:

.. code-block:: cpp

   cookjson::MemorySource source ("{ \"id\": 12 }");
   cookjson::JsonReader<cookjson::MemorySource> reader (source);

   while (reader.hasNext ())
   {
       if (reader.next () == cookjson::Event::VALUE_NUMBER)
       {
           int id = reader.getInt<int> ();
       }
   }

**Two ways to read.**
   Use :doc:`the DOM <guide/dom>` for values in any order, or to keep or change them. Use
   :doc:`the events <guide/events>` of the reader for large documents, or to fill your own
   classes. Both work together: ``readValue ()`` reads a part of a document into memory.

**Writing too.**
   ``toJson ()`` writes a value from memory, and ``JsonWriter`` writes piece by piece. See
   :doc:`guide/writing`.

**You call the reader.**
   There is no handler to write. A nested object is a function call, and what you
   have read so far is in local variables.

**Headers only.**
   There is nothing to link, and no dependency other than the standard library.

**UTF-8 and UTF-16.**
   Both are parsed directly, without converting one to the other.

**Exact numbers.**
   ``getDouble ()`` always gives the closest ``double``, and ``getInt ()`` never
   truncates.

**Little memory.**
   The reader does not keep the document. Strings are only copied if they have escapes or are
   split between two reads, and the memory for that comes from your allocator.

**Fast.**
   The reader and the writer are faster than RapidJSON on most UTF-8 documents. See :doc:`reference/performance`.

Version
-------

This is the documentation of the ``master`` branch. The latest version is |version|, see the
`releases <https://github.com/coconut2015/cookjson-cpp/releases>`__.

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
   guide/writing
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

   reference/reader
   reference/value
   reference/writer
   reference/sources
   reference/strings
   reference/events
   reference/utilities
   reference/version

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
- Writing JSON? See :doc:`guide/writing`.
- Looking something up? See :doc:`reference/value`, :doc:`reference/reader` and
  :doc:`reference/writer`.
