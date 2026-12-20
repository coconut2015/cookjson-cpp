Quick Start
===========

This program reads an array of items, each with a name and a price. It is
:source:`examples/example_parser.cpp <examples/example_parser.cpp>`.

.. literalinclude:: ../../examples/example_parser.cpp
   :language: cpp
   :start-at: #include <iostream>

It prints:

.. code-block:: text

   café: 3.5
   tea: 2

What the parts do:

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

- :doc:`../guide/events` explains the events and their order.
- :doc:`../guide/nested` reads objects inside of objects.
