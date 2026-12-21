Writer
======

``toJson ()`` writes a value from memory, and ``JsonWriter`` writes piece by piece to an output.
:doc:`../guide/writing` explains how to use them.

.. doxygenfunction:: cookjson::toJson

.. doxygenclass:: cookjson::JsonWriter

Outputs
-------

.. doxygentypedef:: cookjson::StringOutput

.. doxygentypedef:: cookjson::Utf16StringOutput

.. doxygenclass:: cookjson::BasicStringOutput

.. doxygentypedef:: cookjson::FileOutput

.. doxygentypedef:: cookjson::Utf16FileOutput

.. doxygenclass:: cookjson::BasicFileOutput

.. doxygentypedef:: cookjson::StreamOutput

.. doxygentypedef:: cookjson::Utf16StreamOutput

.. doxygenclass:: cookjson::BasicStreamOutput

.. doxygentypedef:: cookjson::EncodedOutput

.. doxygentypedef:: cookjson::Utf16EncodedOutput

.. doxygenclass:: cookjson::BasicEncodedOutput
