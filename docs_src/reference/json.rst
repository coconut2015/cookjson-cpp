What Is Accepted
================

The reader follows `RFC 8259 <https://www.rfc-editor.org/rfc/rfc8259>`__, the JSON
standard. A few things that are not JSON can be allowed with an option of the reader.

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Input
     - Result
   * - Any value as the root, such as ``12``
     - Accepted
   * - A byte order mark at the start
     - Skipped
   * - ``//`` and ``/* */`` comments
     - Error, unless ``setAllowComments (true)`` was called
   * - Trailing commas, such as ``[ 1, ]``
     - Error, unless ``setAllowTrailingCommas (true)`` was called
   * - ``NaN``, ``Infinity`` and ``-Infinity``
     - Error, unless ``setAllowNanAndInfinity (true)`` was called. They are numbers then, and
       ``getDouble ()`` returns their values.
   * - ``\'`` in a string
     - Error, unless ``setAllowEscapedApostrophe (true)`` was called
   * - Strings in single quotes, keys without quotes
     - Error
   * - ``+1``, ``01``, ``.5``, ``1.``, ``nan``, ``Inf``
     - Error
   * - Control characters in a string, such as a new line
     - Error. They have to be escaped.
   * - Unpaired surrogates in ``\u`` escapes
     - Error
   * - Text that is not valid UTF-8 or UTF-16 in a string
     - Error if ``setValidateEncoding (true)`` was called. Otherwise, the string has it as it is.
   * - The same key twice in an object
     - Not checked. Both are events. A ``JsonValue`` has both, and finds the last one.
   * - Anything after the document
     - Not checked, unless ``finish ()`` is called

The reader has no limit for the nesting of objects and arrays, or for the length of strings and
numbers, other than the memory. The reader does not use recursion, but your functions may
do so. If the input is not trusted, check ``getDepth ()`` before you call them.

A ``JsonValue`` can have 1000 levels, unless you pass another limit to ``readValue ()``.
