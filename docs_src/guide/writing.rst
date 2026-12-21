Writing JSON
============

There are two ways, as for reading: write a value that is in memory, or write a document piece
by piece.

Values in memory
----------------

``toJson ()`` returns a value with everything in it as a ``std::string``. With a second
argument, it is indented:

.. literalinclude:: ../../tests/docs/writing.cpp
   :language: cpp
   :start-after: // [value]
   :end-before: // [value end]

This prints:

.. literalinclude:: ../../tests/docs/writing.txt
   :language: text
   :lines: 1-8

Piece by piece
--------------

``JsonWriter`` writes your own classes without making values of them first, and documents that
are larger than the memory:

.. literalinclude:: ../../tests/docs/writing.cpp
   :language: cpp
   :start-after: // [pieces]
   :end-before: // [pieces end]

.. literalinclude:: ../../tests/docs/writing.txt
   :language: text
   :lines: 9

- ``write (value)`` writes any value: a string, a number of any type, a ``bool``, ``nullptr``,
  or a ``JsonValue``.
- In an object, ``write (key, value)``, ``startObject (key)`` and ``startArray (key)`` write the
  key too. ``writeKey ()`` writes only the key.
- Keys and strings can be a NUL terminated ``const char*``, a ``std::string`` or a ``StringRef``.
  For characters that are not NUL terminated, put the pointer and the size in braces:
  ``write ({text, size})``. Without them, ``write (text, size)`` writes a key and a number.
- Commas and escapes are written for you.
- Always call ``finish ()`` at the end. Without it, the last part is missing.

To indent the document, give the number of spaces after the output:
``writer (output, 2)``. Each element of an array is then in its own line. To have arrays in one
line, such as a list of numbers, call ``setSingleLineArrays (true)``:

.. code-block:: cpp

   cookjson::JsonWriter<cookjson::StringOutput> writer (output, 2);
   writer.setSingleLineArrays (true);
   writer.write (cookjson::parseJson ("{\"name\":\"lamp\",\"cm\":[10,20,30]}"));
   writer.finish ();

.. code-block:: json

   {
     "name": "lamp",
     "cm": [10, 20, 30]
   }

An array keeps the setting it started with, so you can turn it on only for some arrays. An object
in such an array is still written in several lines.

If a call would make the document invalid, such as a value without a key in an object, it throws
an exception with ``JsonError::STATE``. So does ``finish ()`` if an object or array was not
ended. Only duplicate keys are not found.

Text that is already JSON
-------------------------

``writeRaw ()`` writes a value that you have as JSON text, such as one from a cache or a database,
without parsing it:

.. literalinclude:: ../../tests/docs/writing.cpp
   :language: cpp
   :start-after: // [raw]
   :end-before: // [raw end]

With ``[1,2,3]``, this prints:

.. literalinclude:: ../../tests/docs/writing.txt
   :language: text
   :lines: 10

The text is written as it is, also in an indented document. It is not checked, so it has to be
exactly one value. If you are not sure that it is, use ``write (parseJson (text))``.

Files and streams
-----------------

The output is the template parameter of the writer:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Output
     - Writes
   * - ``StringOutput``
     - UTF-8 to the end of a ``std::string``
   * - ``FileOutput``
     - UTF-8 to a ``FILE*``
   * - ``StreamOutput``
     - UTF-8 to a ``std::ostream``
   * - ``Utf16StringOutput``
     - UTF-16 to the end of a ``std::u16string``
   * - ``Utf16FileOutput``
     - UTF-16 to a ``FILE*``
   * - ``Utf16StreamOutput``
     - UTF-16 to a ``std::ostream``

.. code-block:: cpp

   std::FILE* file = std::fopen ("data.json", "wb");
   // check that file is not null
   cookjson::FileOutput output (file);
   cookjson::JsonWriter<cookjson::FileOutput> writer (output);
   writer.write (root);
   writer.finish ();
   if (std::fclose (file) != 0)
   {
       // not everything was written
   }

If writing fails, there is an exception with ``JsonError::IO``. Files and streams can keep the
last part in a buffer of their own, so also check the result of closing them.

UTF-16 is in the byte order of the machine. ``Utf16FileSource<>`` and ``Utf16StreamSource<>``
can read it.

Byte order mark
^^^^^^^^^^^^^^^

Some programs need a byte order mark (BOM) at the start of a file to recognize UTF-8 or UTF-16.
There is none by default. To write one, give ``true`` after the number of spaces to indent with:

.. code-block:: cpp

   cookjson::JsonWriter<cookjson::Utf16FileOutput> writer (output, 0, true);
   writer.write (root);
   writer.finish ();

It works with every output, and writes the mark in the encoding of the output. The reader skips
a byte order mark, so it can read these files too.

Other outputs
^^^^^^^^^^^^^

For anything else, write a class with a function ``write ()``:

.. code-block:: cpp

   class MyOutput
   {
   public:
       typedef char char_type;         // or char16_t

       // The text is only valid during the call.
       void write (const char* text, std::size_t size);
   };

The writer collects small pieces before it calls this.

Numbers
-------

A ``double`` gets the fewest digits that are still read as exactly the same number: ``0.1`` is
written as ``0.1``. The locale of the program does not matter.

A ``double`` always has a fraction or an exponent, such as ``2.0``, so that it is still
different from the integer ``2``.

JSON does not have infinity or NaN, so these throw an exception with ``JsonError::RANGE``. A
``JsonValue`` can have infinity if the document had a number that was too large, such as
``1e999``. If the program that reads the document accepts them, call
``setWriteNanAndInfinity (true)`` of the writer to write ``NaN``, ``Infinity`` and
``-Infinity``. The reader of cookjson-cpp reads them after ``setAllowNanAndInfinity (true)``.

To write fewer digits, call ``setMaxDecimalPlaces (places)``. The number is rounded as
``printf ()`` rounds it, with halfway cases to even digits:

.. code-block:: cpp

   writer.setMaxDecimalPlaces (2);
   writer.write (2.0 / 3);     // 0.67
   writer.write (0.001);       // 0.0
   writer.write (1.5);         // 1.5

Strings
-------

Only quotes, backslashes and control characters are escaped. Everything else is written as it
is, and not checked: your strings have to be valid UTF-8 or UTF-16.

If you are not sure that they are, call ``setValidateEncoding (true)`` of the writer. A key or
string that is not valid then throws an exception with ``JsonError::SYNTAX``, and is not written.
This also checks the text for ``writeRaw ()``.

For a document that is all ASCII, call ``setEscapeNonAscii (true)``. Other characters are then
written as ``\u`` escapes, such as ``\u00e9`` for ``é``, and keys and strings are checked as
with ``setValidateEncoding (true)``.
