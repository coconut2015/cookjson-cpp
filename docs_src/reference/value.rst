Values
======

The tree of values in memory, which :doc:`../guide/dom` explains.

Reading values
--------------

.. doxygenfunction:: cookjson::parseJson(const StringRef &json)

.. doxygenfunction:: cookjson::parseJson(const Utf16StringRef &json)

.. doxygenfunction:: cookjson::readValue

.. doxygenvariable:: cookjson::DEFAULT_MAX_DEPTH

Types
-----

.. doxygentypedef:: cookjson::JsonValue

.. doxygentypedef:: cookjson::JsonArray

.. doxygentypedef:: cookjson::JsonObject

.. doxygentypedef:: cookjson::Utf16JsonValue

.. doxygentypedef:: cookjson::Utf16JsonArray

.. doxygentypedef:: cookjson::Utf16JsonObject

.. doxygenenum:: cookjson::JsonType

.. doxygenfunction:: cookjson::getTypeName

BasicJsonValue
--------------

.. doxygenclass:: cookjson::BasicJsonValue

BasicJsonArray
--------------

.. doxygenclass:: cookjson::BasicJsonArray

BasicJsonObject
---------------

.. doxygenclass:: cookjson::BasicJsonObject

BasicJsonMember
---------------

.. doxygenclass:: cookjson::BasicJsonMember
