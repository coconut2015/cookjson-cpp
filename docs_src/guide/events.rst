Events
======

``JsonReader`` turns a document into events. ``next ()`` moves to the next one and
returns it, and ``getEvent ()`` returns the current one again.

If you would rather have the document in memory, see :doc:`dom`.

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Event
     - Meaning
   * - ``START_OBJECT``, ``END_OBJECT``
     - ``{`` and ``}``
   * - ``START_ARRAY``, ``END_ARRAY``
     - ``[`` and ``]``
   * - ``KEY_NAME``
     - The name of a name / value pair. Its value follows.
   * - ``VALUE_STRING``
     - A string. Read it with ``getString ()``.
   * - ``VALUE_NUMBER``
     - A number. Read it with ``getInt ()``, ``getDouble ()`` or ``getString ()``.
   * - ``VALUE_TRUE``, ``VALUE_FALSE``, ``VALUE_NULL``
     - ``true``, ``false`` and ``null``
   * - ``NONE``
     - ``next ()`` was not called yet, it failed, or ``finish ()`` was called.

The order of events
-------------------

This program prints each event and the depth, which is the number of objects and
arrays that are open:

.. literalinclude:: ../../tests/docs/events.cpp
   :language: cpp
   :start-at: #include <iostream>

For ``{ "id": 12, "tags": [ "a", null ] }``, it prints:

.. literalinclude:: ../../tests/docs/events.txt
   :language: text

The depth includes an object or array from its start event on, but no longer at its
end event.

The reader checks the syntax as it goes. After a ``KEY_NAME`` there is always a value,
and each start has its end, so you do not have to check for that.

The end of the document
-----------------------

``hasNext ()`` is false once the root value is complete. The root can be any value,
so ``12`` is a document with one event.

The reader stops there, and does not look at what follows. Call ``finish ()`` to check
that it is only white space. Without it, ``[ 1 ] x`` is not an error.

Reading what you need
---------------------

``next ()`` does not convert numbers. That is done by ``getInt ()`` and
``getDouble ()``, so you only pay for the values that you read. You can also stop at
any time, without reading the rest of the document.
