Quick Start
===========

The same document is read in both ways here: into memory, and with the events of the parser. It
is an array of items, each with a name and a price.

Into memory
-----------

This is :source:`examples/example_dom.cpp <examples/example_dom.cpp>`:

.. literalinclude:: ../../examples/example_dom.cpp
   :language: cpp
   :start-at: #include <iostream>

It prints:

.. code-block:: text

   café: 3.5
   tea: 2

What the parts do:

- ``parseJson ()`` reads the whole document. For files and streams, see :doc:`../guide/dom`.
- ``getArray ()`` is a ``std::vector`` of values.
- ``item["name"]`` is the value of a key. If it is missing, this throws an exception.
- ``getString ()`` and ``getDouble ()`` read a value, and throw an exception if it has another
  type.

With events
-----------

This does not keep the document, and puts each item in a class of its own. It is
:source:`examples/example_parser.cpp <examples/example_parser.cpp>`:

.. literalinclude:: ../../examples/example_parser.cpp
   :language: cpp
   :start-at: #include <iostream>

It prints the same. What the parts do:

- ``MemorySource`` is the input. It does not copy the text, which has to stay valid
  while it is parsed. :doc:`../guide/sources` has the others, for files and streams.
- ``JsonParser`` takes the type of the source as its template parameter.
- ``next ()`` moves to the next event and returns it. ``hasNext ()`` is false after
  the end of the document.
- ``readItem ()`` reads one object, and returns at its end. The loop ends there,
  since the event is then ``END_OBJECT`` and not ``KEY_NAME``.
- ``getString ()`` and ``getDouble ()`` read the current event.
- ``finish ()`` checks that nothing follows the document.
- Every error is a ``JsonException``, whose message has the line and column.

``readItem ()`` ignores other keys, but only if their values are not objects or
arrays. :doc:`../guide/nested` shows how to skip those too.

Next steps
----------

- :doc:`../guide/dom` has more about values in memory, and how to change them.
- :doc:`../guide/events` explains the events and their order.
- :doc:`../guide/nested` reads objects inside of objects.
