Memory and Allocators
=====================

When the reader and the writer allocate memory, and how to give them your own allocator.

What is allocated
-----------------

The reader allocates memory for

- a string or number that has escapes, or is split between two parts of the input. The
  buffer for this is reused, and grows to the longest one.
- objects and arrays that are nested more than 64 deep, with one bit for each level.

Everything else refers to the memory of the source. Many documents are parsed from
memory without any allocation.

Each of these is one block of memory from the allocator, which doubles when it is full. As in
RapidJSON, nothing in the library uses ``std::vector``: not the reader, the writer, the sources or
the DOM.

Your own allocator
------------------

The second template parameter is a standard allocator, ``std::allocator`` by default. If it has
state, pass it to the constructor:

.. code-block:: cpp

   cookjson::JsonReader<cookjson::MemorySource, Allocator> reader (source, allocator);

It can be any allocator of C++11, and its value type does not matter. The sources for files and
streams have their own allocator for the buffer, as the template parameter and the last argument of
the constructor:

.. code-block:: cpp

   cookjson::FileSource<Allocator> source (file, 8192, allocator);

With cookmem
------------

`cookmem <https://github.com/coconut2015/cookmem>`__ is a library for memory contexts, by the
author of cookjson-cpp. A context gets large pieces of memory from the system, and gives out
small ones quickly. It is also only headers and C++11, and its ``cookmem::Allocator`` works with
cookjson-cpp as it is. cookjson-cpp does not need it.

It is a good fit for JSON in three ways.

Release everything at once
^^^^^^^^^^^^^^^^^^^^^^^^^^

A document in memory has many small values. With a context, they do not have to be freed one by
one:

.. literalinclude:: ../../tests/docs/allocator.cpp
   :language: cpp
   :start-after: // [release]
   :end-before: // [release end]

``create ()`` puts the root value into the context too. ``releaseAll ()`` then frees it with
everything in it, and the next document uses the same memory again. Nothing that uses the
context can be used after that, which is why the reader is inside of ``parse ()``.

On an Apple M6, this makes parsing a document into memory and freeing it about 1.4 times as
fast as ``std::allocator`` for records, and 2.1 times for small nested arrays. It is then faster
than the ``Document`` of RapidJSON with records.

Limit the memory
^^^^^^^^^^^^^^^^

If the input is not trusted, a limit keeps a document from using all memory of the program. The
reader then throws ``std::bad_alloc``:

.. literalinclude:: ../../tests/docs/allocator.cpp
   :language: cpp
   :start-after: // [limit]
   :end-before: // [limit end]

Use your own buffer
^^^^^^^^^^^^^^^^^^^

With a ``FixedArena``, all memory comes from a buffer, and none from the system:

.. literalinclude:: ../../tests/docs/allocator.cpp
   :language: cpp
   :start-after: // [buffer]
   :end-before: // [buffer end]

Together, the three functions print:

.. literalinclude:: ../../tests/docs/allocator.txt
   :language: text

The `tutorials of cookmem <https://coconut2015.github.io/cookmem/tutorials.html>`__ show more,
such as finding leaks and memory statistics.

.. _allocators-values:

Values in memory
----------------

``readValue ()`` uses the allocator of the reader for the :doc:`values <dom>`. Each long string,
array and object is one allocation, of exactly its size. Numbers, short strings and empty arrays
and objects need none.

As in RapidJSON, a value does not keep its allocator, so that it stays 16 bytes. Functions that
need memory take it as the last argument, which is ``Allocator ()`` by default:

.. code-block:: cpp

   Value text ("a string that is not short", allocator);
   root["tags"].getArray ().push_back (std::move (text), allocator);
   root.getObject ().add ("count", Value (2), allocator);
   root.setPointer ("/size/width", Value (10), allocator);

All memory of a value must come from the same allocator. How it is freed depends on the
allocator:

- An allocator without state, such as ``std::allocator``, can be made again when it is needed.
  A value then frees its memory itself, and ``=`` copies it. ``Value::FREES_MEMORY`` is true.
- With an allocator that has state, such as ``cookmem::Allocator``, a value cannot know it, and
  frees nothing by itself. Its memory is freed with that of the allocator, as ``releaseAll ()``
  does, or with ``value.destroy (allocator)``. Values that are removed from an array or object
  are not freed either. A value that is passed to a function that adds or sets it, such as
  ``push_back ()``, is freed if the function throws. A copy is made with
  ``Value copy (other, allocator)``, and ``=`` of a value that is not moved does not compile.

Moving a value only moves the pointer to its memory, so the memory, such as a context, must not
end before the value does.

Writing
-------

``JsonWriter`` keeps one byte for each object and array that is open, in a block that starts
with 16 bytes. Its buffer of 1024 characters is in the writer. The allocator is again the second template parameter and the last
argument of the constructor:

.. code-block:: cpp

   cookjson::JsonWriter<cookjson::StringOutput, Allocator> writer (output, 0, false, allocator);

The string of a ``StringOutput`` uses its own allocator. ``toJson ()`` returns a ``std::string``, with
``std::allocator``.

Threads
-------

A reader or writer must be used from one thread at a time. Different ones do not share anything,
unless their allocators do. A context of cookmem must also be used from one thread at a time, so
give each thread its own.
