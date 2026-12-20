UTF-16
======

If the text is already UTF-16, parse it as it is, with ``Utf16MemorySource``:

.. literalinclude:: ../../tests/docs/utf16.cpp
   :language: cpp
   :start-at: #include <iostream>

.. literalinclude:: ../../tests/docs/utf16.txt
   :language: text

The source decides the encoding. Nothing is converted to UTF-8:

- ``getString ()`` returns a ``Utf16StringRef``.
- ``getString (str)`` copies to a ``std::u16string``, or any string type that has
  ``assign (const char16_t*, std::size_t)``.
- Columns and offsets count 16-bit code units instead of bytes.

In memory, the code units have to be in the byte order of the machine.

Values in memory
----------------

``parseJson ()`` with UTF-16 text returns a ``Utf16JsonValue``, and so does ``readValue ()`` with a
reader for UTF-16. Keys and strings are then UTF-16 too:

.. code-block:: cpp

   cookjson::Utf16JsonValue root = cookjson::parseJson (u"{ \"id\": 12 }");
   int id = root[u"id"].getInt<int> ();

Converting
----------

``toUtf8 ()`` and ``toUtf16 ()`` convert a text to the other encoding. This is useful if only some
strings are needed in UTF-16, or the document and the rest of your program differ:

.. code-block:: cpp

   std::u16string name = cookjson::toUtf16 (reader.getString ());
   writer.write ("name", cookjson::toUtf8 (name));

   cookjson::Utf16JsonValue root = cookjson::parseJson (cookjson::toUtf16 (json));

They throw an exception with ``JsonError::SYNTAX`` if the text is not valid.

Files and streams
-----------------

``Utf16FileSource<>`` and ``Utf16StreamSource<>`` read UTF-16 from a ``FILE*`` or a
``std::istream``, in either byte order. See :doc:`sources`.

To write UTF-16, use ``toJson ()`` with a ``Utf16JsonValue``, or the outputs in :doc:`writing`.

For UTF-16 from somewhere else, write :doc:`a source <sources>` that has ``char16_t`` in ``read ()`` and declares it:

.. code-block:: cpp

   class MySource
   {
   public:
       typedef char16_t char_type;

       bool read (const char16_t*& begin, const char16_t*& end);
   };
