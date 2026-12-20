JsonReader
==========

This is the pull parser. A reader reads one document, and cannot be copied. ``Source`` is
:doc:`the input <../guide/sources>`, and ``Allocator`` is :doc:`a standard allocator
<../guide/allocators>`.

Functions that are called at the wrong event throw an exception with
``JsonError::STATE``, such as ``getDouble ()`` at a string.

.. doxygenclass:: cookjson::JsonReader
