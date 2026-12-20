Nested Objects and Arrays
=========================

Write a function for each kind of object, and call it where the object starts. Here,
items have a maker, and both have a name:

.. code-block:: json

   [ { "name": "lamp", "size": { "name": "small", "cm": [ 10, 20 ] },
       "maker": { "name": "Acme", "city": "Oslo" }, "price": 12.5 },
     { "name": "cup", "price": 3, "maker": null } ]

.. literalinclude:: ../../tests/docs/nested.cpp
   :language: cpp
   :start-after: // [read]
   :end-before: // [read end]

``readMaker ()`` reads up to the end of its object, so ``readItem ()`` goes on with the
next key of the item. The names cannot be mixed up, since each function only sees the
keys of its own object.

The loop in the caller ends at the ``END_ARRAY``:

.. literalinclude:: ../../tests/docs/nested.cpp
   :language: cpp
   :start-after: // [main]
   :end-before: // [main end]

.. literalinclude:: ../../tests/docs/nested.txt
   :language: text

The functions are templates, so that they work with any source.

.. _nested-skip:

Skipping a value
----------------

The ``size`` above is not used, but it is an object with its own keys. It has to be
skipped as a whole, or the loop in ``readItem ()`` would end at the wrong place. The
depth tells where it ends:

.. literalinclude:: ../../tests/docs/nested.cpp
   :language: cpp
   :start-after: // [skip]
   :end-before: // [skip end]

Call it at the value, not at its key. If it is not an object or array, there is
nothing to do, since the next ``next ()`` moves past it.

Reading a part into memory
--------------------------

If it is easier to have an object or array in memory, ``readValue (parser)`` reads it at its
start event, and the loop goes on after it. See :doc:`dom`.

Checking the type
-----------------

In the second item, ``maker`` is ``null``. That is why ``readItem ()`` checks for
``START_OBJECT`` before it calls ``readMaker ()``.

``getString ()``, ``getInt ()`` and ``getDouble ()`` check this by themselves. If a price
is not a number, ``getDouble ()`` throws an exception with its line and column.
