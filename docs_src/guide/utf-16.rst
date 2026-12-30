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

Other encodings
---------------

``AutoSource<>`` reads a document in UTF-8 or UTF-16 from a source of bytes, such as a
``StreamSource<>``, and gives the reader UTF-8. ``Utf16AutoSource<>`` gives it UTF-16. UTF-16 can
be little or big endian, and there can be a byte order mark or not:

.. literalinclude:: ../../tests/docs/encodings.cpp
   :language: cpp
   :start-at: int

.. literalinclude:: ../../tests/docs/encodings.txt
   :language: text

- The encoding is found from the byte order mark. Without one, it is found from the zeros in the
  first bytes, at most 4, since JSON starts with an ASCII character.
- ``getEncoding ()`` tells the encoding after the first ``read ()`` that does not fail. Before, it
  is ``Encoding::UNKNOWN``, which is also the value of ``Encoding ()``.
- UTF-8 is passed on to a reader of UTF-8 as it is, and UTF-16 to a reader of UTF-16 only gets
  its bytes in the right order. Everything else is converted, and has to be valid, or there is an
  exception with ``JsonError::SYNTAX``.
- If the input ends inside of a character that is converted, or of a UTF-16 code unit, there is an
  exception with ``JsonError::UNEXPECTED_EOF``.
- Columns and offsets count the characters that the reader gets, so they are for the converted
  text, and do not include the byte order mark. Text that cannot be converted has no position.

``EncodedOutput<>`` and ``Utf16EncodedOutput<>`` do the opposite for a writer of UTF-8 or UTF-16.
They write the bytes of the encoding that is given to an output of bytes. With the ``writeBOM``
argument of the writer, the document starts with the byte order mark of that encoding.

UTF-32 is not supported, since it is not practical: hardly any JSON is stored or sent in it.
It is still found, so that reading it fails with ``JsonError::SYNTAX`` and the message "UTF-32 is
not supported", and ``getEncoding ()`` says ``UTF32LE`` or ``UTF32BE``. An output for UTF-32 or
``UNKNOWN`` throws ``JsonError::STATE``.
If you need it, please raise an issue at `GitHub <https://github.com/coconut2015/cookjson-cpp/issues>`_.
