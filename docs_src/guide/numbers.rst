Numbers
=======

For the reader, every number is a ``VALUE_NUMBER``. You choose the type when you read it:

.. code-block:: cpp

   int count = reader.getInt<int> ();
   std::int64_t id = reader.getInt ();      // std::int64_t is the default
   double price = reader.getDouble ();

Integers
--------

``getInt<T> ()`` works with any integer type except ``bool``. It throws an exception
with ``JsonError::RANGE`` if the number does not fit, or if it has a fraction or an
exponent. ``2.0`` and ``1e3`` are therefore not integers.

``isIntegralNumber ()`` tells how a number is written, without reading it. It is also true
for integers that are too large for any type.

Doubles
-------

``getDouble ()`` gives the closest ``double``, for every number. Numbers that are too large
give infinity. The locale of the program does not matter.

Other types
-----------

``getString ()`` returns a number as it is in the document. Use it for types such as
decimals or big integers.

Values in memory
----------------

In a ``JsonValue``, every number has the type ``JsonType::NUMBER``. ``getInt<T> ()``,
``getDouble ()`` and ``isIntegralNumber ()`` work in the same way, and ``isInt<T> ()`` tells if
``getInt<T> ()`` works:

.. code-block:: cpp

   if (value.isInt<int> ())
   {
       int count = value.getInt<int> ();
   }

The text is not kept, so ``getString ()`` does not work for numbers there. Integers are exact if
they fit in 64 bits, signed or not. Larger ones are the closest ``double``, and
``isIntegralNumber ()`` is still true for them.

An example
----------

.. literalinclude:: ../../tests/docs/numbers.cpp
   :language: cpp
   :start-at: #include <iostream>

.. literalinclude:: ../../tests/docs/numbers.txt
   :language: text

An exception from ``getInt ()`` does not stop the reader. As here, you can read the same
number in another way, or go on with ``next ()``.
