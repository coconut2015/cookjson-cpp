Memory and Allocators
=====================

When the parser allocates memory, and how to give it your own allocator.

What is allocated
-----------------

The parser allocates memory for

- a string or number that has escapes, or is split between two parts of the input. The
  buffer for this is reused, and grows to the longest one.
- objects and arrays that are nested more than 64 deep, with one bit for each level.
- a few numbers with many digits, in ``getDouble ()``.

Everything else refers to the memory of the source. Many documents are parsed from
memory without any allocation.

Your own allocator
------------------

The second template parameter is a standard allocator, ``std::allocator`` by default. Pass
an allocator that has state to the constructor:

.. literalinclude:: ../../tests/docs/allocator.cpp
   :language: cpp
   :start-at: #include <iostream>

.. literalinclude:: ../../tests/docs/allocator.txt
   :language: text

This example needs C++17 for ``std::pmr``. The parser itself works with any allocator of
C++11. The value type of the allocator does not matter.

The buffers of ``FileSource`` and ``StreamSource`` have their own allocator, as the template
parameter and the last argument of the constructor:

.. code-block:: cpp

   cookjson::FileSource<Allocator> source (file, 8192, &memory);

.. _allocators-values:

Values in memory
----------------

``readValue ()`` uses the allocator of the parser for the :doc:`values <dom>`, so the value
in the example gets its memory from the buffer too. Each long string and empty array or object
is one allocation, and other arrays and objects are two. Numbers and short strings need none.

A copy uses the allocator that a copy of a ``std::vector`` would, which is the default one for
``std::pmr``. Values that you create, such as ``JsonValue ("a long string")``, take the
allocator as an optional last argument.

Threads
-------

A parser must be used from one thread at a time. Different parsers do not share anything,
unless their allocators do.
