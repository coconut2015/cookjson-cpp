Errors
======

Every error is a ``cookjson::JsonException``, which derives from ``std::exception``. The
only other exceptions are ``std::bad_alloc``, if there is not enough memory or your allocator
cannot allocate that much, and those of your own allocator, source or output.

.. literalinclude:: ../../tests/docs/errors.cpp
   :language: cpp
   :start-at: #include <iostream>

.. literalinclude:: ../../tests/docs/errors.txt
   :language: text

What an exception has
---------------------

- ``what ()`` is the message, with the position.
- ``getLocation ()`` has the ``line``, ``column`` and ``offset`` as numbers. The line is 0
  if the error has no position, as when a file cannot be read, or from a ``JsonValue``.
- ``getError ()`` is the type of the error:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - ``JsonError``
     - Meaning
   * - ``SYNTAX``
     - The input is not valid JSON, the text for ``findPointer ()`` is not a JSON Pointer, or a
       text is not valid UTF-8 or UTF-16 where this is checked.
   * - ``UNEXPECTED_EOF``
     - The input ended in the middle of the document.
   * - ``STATE``
     - A function was called at the wrong event or on the wrong type of value, such as
       ``getDouble ()`` at a string. For the writer, the call would make the document
       invalid.
   * - ``RANGE``
     - The number does not fit in the type, or is infinity or NaN, which cannot be written.
   * - ``IO``
     - The file or stream could not be read or written.
   * - ``DEPTH``
     - Too many arrays and objects are inside of each other for a ``JsonValue``.
   * - ``NOT_FOUND``
     - An object in memory does not have the key, or an array is not that long.

After an error
--------------

If ``next ()`` throws, the reader cannot go on, and ``hasNext ()`` is false. If
``getString ()``, ``getInt ()`` or ``getDouble ()`` throws, the reader is still at the same
event and you can go on.

If the output or the allocator throws, the writer cannot go on. After ``JsonError::STATE``, nothing
was written by that call and you can go on. After ``JsonError::RANGE``, only the number is missing,
so you can write another value: its key, and what is before it in a ``JsonValue``, were written. The
same is true after ``JsonError::SYNTAX``, for a string that is not valid UTF-8 or UTF-16.

Your own errors
---------------

``reader.getLocation ()`` is where the current event starts. Use it to report values that
are valid JSON, but not what your program needs:

.. code-block:: cpp

   if (item.price < 0)
   {
       throw cookjson::JsonException (cookjson::JsonError::RANGE, "the price is negative",
                                      reader.getLocation ());
   }
