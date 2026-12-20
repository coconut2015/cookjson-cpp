Sources
=======

A source gives the parser its input. It is the template parameter of the parser, so
its calls can be inlined.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Source
     - Input
   * - ``MemorySource``
     - UTF-8 in memory, which is not copied
   * - ``Utf16MemorySource``
     - UTF-16 in memory, see :doc:`utf-16`
   * - ``FileSource<>``
     - UTF-8 from a ``FILE*``
   * - ``StreamSource<>``
     - UTF-8 from a ``std::istream``

The source has to exist for as long as the parser, and can only be read once.

To read a document into memory from any of these, give the parser to ``readValue ()``, see
:doc:`dom`. For text that is already in memory, ``parseJson ()`` does not need a source.

Memory
------

.. code-block:: cpp

   std::string json = "...";
   cookjson::MemorySource source (json.data (), json.size ());
   cookjson::JsonParser<cookjson::MemorySource> parser (source);

The text does not have to end with a NUL. If it does, as a string literal, the size can
be left out. The text has to stay valid and unchanged while it is parsed.

Files
-----

.. code-block:: cpp

   std::FILE* file = std::fopen ("data.json", "rb");
   // check that file is not null
   cookjson::FileSource<> source (file);
   cookjson::JsonParser<cookjson::FileSource<> > parser (source);

The source does not close the file. The file is read in blocks, so it can be larger than
the memory.

Streams
-------

.. code-block:: cpp

   std::ifstream stream ("data.json", std::ios::binary);
   cookjson::StreamSource<> source (stream);
   cookjson::JsonParser<cookjson::StreamSource<> > parser (source);

If the file could not be opened, the first ``next ()`` throws an exception with
``JsonError::IO``.

The buffer
----------

``FileSource`` and ``StreamSource`` have a buffer of 8192 bytes. The second argument of the
constructor changes its size, for example ``source (file, 65536)``. The third is the
allocator for it, see :doc:`allocators`.

Your own source
---------------

A source is any class with this function:

.. code-block:: cpp

   bool read (const char*& begin, const char*& end);

It sets ``begin`` and ``end`` to the next part of the input and returns true, or returns
false at the end. A part can have any size, even 0, and can end anywhere, such as in the
middle of a string or a character. It has to stay valid until the next call.

.. literalinclude:: ../../tests/docs/source.cpp
   :language: cpp
   :start-after: // [source]
   :end-before: // [source end]

.. literalinclude:: ../../tests/docs/source.cpp
   :language: cpp
   :start-after: // [main]
   :end-before: // [main end]

.. literalinclude:: ../../tests/docs/source.txt
   :language: text

An exception from ``read ()`` goes through ``next ()`` to your code.
