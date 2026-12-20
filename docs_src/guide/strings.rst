Strings
=======

``getString ()`` of the reader returns the text of a ``KEY_NAME``, ``VALUE_STRING`` or
``VALUE_NUMBER``. Escapes such as ``\n`` and ``\u00e9`` are already replaced.

.. warning::

   The text is only valid until ``next ()`` or ``finish ()`` is called, and is not NUL
   terminated.

Keeping a string
----------------

To keep the text, copy it into a string of your own:

.. code-block:: cpp

   std::string name;
   reader.getString (name);

This works with any string type that has ``assign (const char*, std::size_t)``. An
existing string is reused, so reading many keys into one string rarely allocates
memory.

Without a copy
--------------

``getString ()`` without an argument returns a ``StringRef``, which points to the memory
of the source or the reader. It can be compared directly:

.. code-block:: cpp

   const bool isName = reader.getString () == "name";
   reader.next ();
   if (isName)
   {
       // ...
   }

Compare before calling ``next ()``, as above. This is wrong:

.. code-block:: cpp

   cookjson::StringRef key = reader.getString ();
   reader.next ();
   if (key == "name")      // key is no longer valid

With C++17 or later, a ``StringRef`` converts to ``std::string_view``.

Values in memory
----------------

``getString ()`` of a ``JsonValue`` works in the same ways, but its text stays valid until the
value is changed, moved or destroyed. It is only for strings: the text of a number is not kept.

Characters that are not valid
-----------------------------

The reader does not check that strings are valid UTF-8 or UTF-16, and passes them on as they
are. To check them, call ``setValidateEncoding (true)`` before parsing:

.. code-block:: cpp

   cookjson::JsonReader<cookjson::MemorySource> reader (source);
   reader.setValidateEncoding (true);

A key or string that is not valid is then a ``JsonError::SYNTAX`` at the position where it starts.
This is useful if the input is not trusted, and other code relies on valid text.

Control characters in strings, unknown escapes and unpaired surrogates in ``\u`` escapes are
always errors.
