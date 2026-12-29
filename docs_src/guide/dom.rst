Values in Memory (DOM)
======================

Read a whole document, or a part of it, into a ``JsonValue``. This is a tree of values that
you can go through in any order, keep, and change.

Use the events instead if you read each value once and in order, as in :doc:`nested`. That is
faster and needs less memory.

Reading
-------

``parseJson ()`` parses a document in memory:

.. literalinclude:: ../../tests/docs/dom.cpp
   :language: cpp
   :start-after: // [read]
   :end-before: // [read end]

.. literalinclude:: ../../tests/docs/dom.txt
   :language: text
   :lines: 1-9

- ``value["key"]`` and ``value[0]`` throw an exception if there is no such value. They never
  add one. ``find ()`` returns ``nullptr`` instead.
- ``getString ()``, ``getInt ()`` and the others throw an exception if the value has another
  type. ``getType ()``, ``isObject ()`` and such tell what it is.
- ``isInt<T> ()`` is true if ``getInt<T> ()`` works: the value is a number without a fraction
  or exponent, and fits in the type.
- The text of ``getString ()`` is valid until the value is changed, moved or destroyed. The
  document is not needed after parsing.

Finding a value by its path
---------------------------

``findPointer ()`` finds a value with a `JSON Pointer
<https://www.rfc-editor.org/rfc/rfc6901>`__, such as ``/items/0/id``. It is for paths that come
from a configuration file or a user:

.. literalinclude:: ../../tests/docs/dom.cpp
   :language: cpp
   :start-after: // [pointer]
   :end-before: // [pointer end]

With ``{ "items": [ { "id": 12, "a/b": true } ] }``, this prints for three pointers:

.. literalinclude:: ../../tests/docs/dom.txt
   :language: text
   :lines: 14-16

- Each part after a ``/`` is a key of an object, or an index of an array. The empty pointer is the
  value itself.
- In a key, write ``~1`` for ``/`` and ``~0`` for ``~``.
- If the value is not there, the result is ``nullptr``. If the text is not a pointer, such as
  ``items/0``, there is an exception with ``JsonError::SYNTAX``.

``setPointer ()`` sets a value, and creates the objects and arrays on the way to it.
``removePointer ()`` removes one:

.. literalinclude:: ../../tests/docs/dom.cpp
   :language: cpp
   :start-after: // [edit]
   :end-before: // [edit end]

.. literalinclude:: ../../tests/docs/dom.txt
   :language: text
   :lines: 19

- The part ``-`` is the end of an array, so it adds a value there. So does the index that is the
  size of the array.
- A new object or array is an array if the next part is ``0`` or ``-``, and an object otherwise.
- If a part is in a string or a number, or is past the end of an array, there is an exception,
  and nothing is changed. ``createPointer ()`` finds or creates a value, and leaves a new one
  null.

Comparing
---------

``==`` compares two values with everything in them:

.. literalinclude:: ../../tests/docs/dom.cpp
   :language: cpp
   :start-after: // [compare]
   :end-before: // [compare end]

.. literalinclude:: ../../tests/docs/dom.txt
   :language: text
   :lines: 17-18

- Numbers are equal if they have the same value, so ``2`` and ``2.0`` are.
- The order of the keys of an object does not matter, except for those that are the same:
  ``{"a":1,"a":2}`` and ``{"a":2,"a":1}`` are not equal. If all keys are in the same order,
  comparing is faster.

Files, and parts of a document
------------------------------

``readValue ()`` reads a value from a reader, so it works with any source. It reads the value
at the current event, and the reader is at the end of it afterwards. Before the first event it
reads the whole document, and at a key it reads the value of the key.

This reads a whole file:

.. code-block:: cpp

   std::ifstream stream ("data.json", std::ios::binary);
   cookjson::StreamSource<> source (stream);
   cookjson::JsonReader<cookjson::StreamSource<> > reader (source);
   cookjson::JsonValue root = cookjson::readValue (reader);
   reader.finish ();

This reads one element after the other, so that a large array is never in memory as a whole:

.. literalinclude:: ../../tests/docs/dom.cpp
   :language: cpp
   :start-after: // [parts]
   :end-before: // [parts end]

After the whole document, call ``finish ()`` to check that nothing follows. ``parseJson ()``
does this by itself.

Creating and changing
---------------------

.. literalinclude:: ../../tests/docs/dom.cpp
   :language: cpp
   :start-after: // [change]
   :end-before: // [change end]

``=`` copies a value with everything in it, as it does with other C++ types. Use ``std::move ()``
to move it without a copy. The moved value is then null.

``getArray ()`` returns a view of an array, with ``size ()``, ``[]``, ``begin ()``, ``end ()``,
``push_back ()``, ``pop_back ()``, ``erase ()`` and ``clear ()``, as on a ``std::vector``. The
view is valid as long as the value is an array and is not moved. Adding to the array or object
that the value is in can move it, so get the view again after that.

``getObject ()`` is the same for an object, which keeps its members in order:

- ``set ()`` replaces the value of a key, or adds it.
- ``add ()`` always adds a member at the end, which is faster.
- ``remove ()`` removes a key.

Each array and object is one block of memory. ``readValue ()`` makes it exactly as large as
needed, and ``push_back ()`` and ``add ()`` double it when it is full.

``toJson (root)`` gives the value as text again, see :doc:`writing`.

What to know
------------

**Keys are compared one by one.**
   This is fast for the usual objects. If an object has thousands of keys and you look up many
   of them, put them in a map first.

**The same key more than once.**
   All members are kept, and ``[]`` and ``find ()`` use the last one.

**Numbers.**
   Integers are exact if they fit in 64 bits, signed or not. Other numbers are the closest
   ``double``. The text of the number is not kept.

**Depth.**
   At most 1000 arrays and objects can be inside of each other, so that a document cannot
   overflow the stack. ``readValue (reader, maxDepth)`` changes this. The reader has no
   limit, and neither do values that you put together yourself.

**UTF-16.**
   ``parseJson ()`` with UTF-16 text returns a ``Utf16JsonValue``.

**Allocators.**
   The values use the allocator of the reader. As in RapidJSON, a value does not keep its
   allocator, so functions that need memory take it as the last argument. With
   ``std::allocator`` there is nothing to pass. See :ref:`allocators-values`.
