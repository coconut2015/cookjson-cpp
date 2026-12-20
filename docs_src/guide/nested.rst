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
skipped as a whole, or the loop in ``readItem ()`` would end at the wrong place. Call
``skipValue ()`` for all keys that you do not know:

- At the start of an object or array, it moves to the end of it.
- At another value, it does nothing.
- At a key, it skips the value of the key.

Go on with ``next ()`` after it, as after reading a value. At the end of an object or array, it
throws an exception with ``JsonError::STATE``, since there is no value to skip.

Leaving an object or array early
--------------------------------

If you have all that you need, ``skipObject ()`` skips the rest of the object that the reader
is in, and ``skipArray ()`` the rest of the array:

.. code-block:: cpp

   while (reader.next () == Event::KEY_NAME)
   {
       const bool found = reader.getString () == "name";
       reader.next ();
       if (found)
       {
           reader.getString (name);
           reader.skipObject ();       // ignore the other keys
           break;
       }
       reader.skipValue ();
   }

Both move to the end event. They only look at the innermost object or array, and do nothing if
it is of the other kind. At the start event, the reader is already inside.

Do not use them for a key that you do not know. If its value is a number, ``skipObject ()``
also skips the keys after it.

What is skipped is still checked by all three functions, so errors in it are not missed.

Reading a part into memory
--------------------------

If it is easier to have an object or array in memory, ``readValue (reader)`` reads it at its
start event, and the loop goes on after it. See :doc:`dom`.

Checking the type
-----------------

In the second item, ``maker`` is ``null``. That is why ``readItem ()`` checks for
``START_OBJECT`` before it calls ``readMaker ()``.

``getString ()``, ``getInt ()`` and ``getDouble ()`` check this by themselves. If a price
is not a number, ``getDouble ()`` throws an exception with its line and column.
