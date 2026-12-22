Performance
===========

How fast cookjson-cpp is, compared with `RapidJSON
<https://github.com/Tencent/rapidjson>`__, for reading and for writing. Both libraries get the
same documents, and numbers are exact in both.

.. contents:: On this page
   :local:
   :depth: 2

Reading
-------

Both libraries read every string and number of a document.

In short, for the reader:

- With UTF-8, cookjson-cpp is faster on 14 of the 18 documents, and on 16 of them if
  RapidJSON uses SIMD instructions. cookjson-cpp does not need those.
- RapidJSON is faster with documents that are mostly brackets (*nested arrays*) or
  ``true``, ``false`` and ``null`` (*literals*).
- They are about the same with short decimals and ``\u`` escapes.
- The default mode of RapidJSON is faster with decimals, but can be wrong in the last
  digits.

Parsing UTF-8
^^^^^^^^^^^^^

Further right is faster. The scale is logarithmic.

.. image:: ../../benchmarks/utf8.svg
   :alt: Speed of cookjson-cpp and RapidJSON with UTF-8

Parsing UTF-16
^^^^^^^^^^^^^^

.. image:: ../../benchmarks/utf16.svg
   :alt: Speed of cookjson-cpp and RapidJSON with UTF-16

.. _performance-gcc-msvc:

Parsing with GCC and MSVC
^^^^^^^^^^^^^^^^^^^^^^^^^

The charts above are from an Apple M6, and these are from x64 computers. They show how many times
as fast as RapidJSON cookjson-cpp is, so dots on the right of 1 mean that cookjson-cpp is faster.
The dot is the median of three runs, and the line goes from the lowest to the highest.

.. image:: ../../benchmarks/utf8-gcc.svg
   :alt: How many times as fast as RapidJSON cookjson-cpp is with UTF-8 and GCC

.. image:: ../../benchmarks/utf8-msvc.svg
   :alt: How many times as fast as RapidJSON cookjson-cpp is with UTF-8 and MSVC

With UTF-8, cookjson-cpp is faster on 15 of the 18 documents with GCC, and on 14 with MSVC. If
RapidJSON uses SIMD instructions, it is 13 with GCC and 11 with MSVC, since RapidJSON is then
faster with long strings.

With UTF-16, cookjson-cpp is faster on 13 of the 18 documents with GCC, and on 14 with MSVC.
RapidJSON has no SIMD code for UTF-16.

.. image:: ../../benchmarks/utf16-gcc.svg
   :alt: How many times as fast as RapidJSON cookjson-cpp is with UTF-16 and GCC

.. image:: ../../benchmarks/utf16-msvc.svg
   :alt: How many times as fast as RapidJSON cookjson-cpp is with UTF-16 and MSVC

The numbers of the charts for UTF-8:

.. list-table::
   :header-rows: 1

   * - Input
     - GCC
     - GCC, SIMD
     - MSVC
     - MSVC, SIMD
   * - one small record
     - 1.18
     - 1.29
     - 1.40
     - 1.17
   * - records
     - 1.61
     - 1.71
     - 1.35
     - 1.22
   * - records, indented
     - 1.31
     - 1.46
     - 1.19
     - 1.13
   * - integers
     - 1.02
     - 1.01
     - 1.37
     - 1.38
   * - short decimals
     - 0.87
     - 0.93
     - 0.93
     - 0.95
   * - 17 digit decimals
     - 1.81
     - 1.77
     - 1.75
     - 1.73
   * - short strings
     - 2.01
     - 2.53
     - 1.58
     - 1.66
   * - long strings
     - 4.40
     - 0.62
     - 10.51
     - 0.75
   * - escaped strings
     - 2.03
     - 2.45
     - 0.99
     - 1.00
   * - ``\u`` escapes
     - 0.91
     - 1.00
     - 1.19
     - 1.18
   * - Chinese strings
     - 3.52
     - 0.82
     - 6.92
     - 1.05
   * - nested arrays
     - 0.98
     - 1.07
     - 0.43
     - 0.59
   * - literals
     - 1.06
     - 1.11
     - 0.96
     - 1.12
   * - large.json
     - 1.08
     - 1.23
     - 1.01
     - 0.96
   * - sample.json
     - 3.30
     - 1.23
     - 2.33
     - 1.19
   * - alotofkeys.json
     - 2.16
     - 1.41
     - 2.84
     - 0.99
   * - mixed.json
     - 1.42
     - 1.30
     - 1.50
     - 1.13
   * - paragraphs.json
     - 3.46
     - 0.55
     - 6.20
     - 0.67

.. _performance-dom:

Reading values into memory
^^^^^^^^^^^^^^^^^^^^^^^^^^

Building a ``JsonValue``, going through it and freeing it is faster than with the ``Document``
of RapidJSON on 12 of the 18 documents, and on 5 if RapidJSON uses SIMD instructions. Both have
exact numbers.

- cookjson-cpp is much faster with long strings, and RapidJSON with small nested arrays (about
  3 times). With records, they are about the same.
- RapidJSON takes memory in large blocks, and frees it only when the whole document is
  destroyed. With an allocator that can free single values, as in cookjson-cpp, cookjson-cpp
  is faster on 14 of the 18, and on 12 with SIMD.
- With a context of cookmem that is freed at once, see :doc:`../guide/allocators`, cookjson-cpp
  is about 1.3 times as fast as RapidJSON with records, and half as fast with small nested
  arrays.
- cookjson-cpp needs less memory for most documents, also for small nested arrays.

.. _performance-writer:

Writing
-------

Both libraries get the same keys, strings and numbers, and write them to a string in memory.

In short:

- With UTF-8, ``JsonWriter`` is faster on 16 of the 18 documents, and on 15 if RapidJSON uses
  SIMD instructions. RapidJSON with SIMD is faster with long strings.
- With UTF-16, it is faster on 12 of the 18. RapidJSON is faster with ``large.json``, and about
  as fast with records, escapes and brackets.
- ``JsonWriter`` always checks that the calls make a valid document. RapidJSON only does in a
  debug build.

Writing UTF-8
^^^^^^^^^^^^^

.. image:: ../../benchmarks/write-utf8.svg
   :alt: Speed of the writers of cookjson-cpp and RapidJSON with UTF-8

Writing UTF-16
^^^^^^^^^^^^^^

.. image:: ../../benchmarks/write-utf16.svg
   :alt: Speed of the writers of cookjson-cpp and RapidJSON with UTF-16

Writing with GCC and MSVC
^^^^^^^^^^^^^^^^^^^^^^^^^

On x64, the number of documents on which ``JsonWriter`` is faster is:

.. list-table::
   :header-rows: 1

   * -
     - UTF-8
     - UTF-8, SIMD in RapidJSON
     - UTF-16
   * - GCC
     - 17 of 18
     - 13 of 18
     - 17 of 18
   * - MSVC
     - 15 of 18
     - 11 of 18
     - 14 of 18

RapidJSON is faster there with integers. With MSVC, it is also faster with documents that are
mostly brackets or literals. The charts are read as :ref:`those of the reader
<performance-gcc-msvc>`.

.. image:: ../../benchmarks/write-utf8-gcc.svg
   :alt: How many times as fast as RapidJSON the writer of cookjson-cpp is with UTF-8 and GCC

.. image:: ../../benchmarks/write-utf8-msvc.svg
   :alt: How many times as fast as RapidJSON the writer of cookjson-cpp is with UTF-8 and MSVC

.. image:: ../../benchmarks/write-utf16-gcc.svg
   :alt: How many times as fast as RapidJSON the writer of cookjson-cpp is with UTF-16 and GCC

.. image:: ../../benchmarks/write-utf16-msvc.svg
   :alt: How many times as fast as RapidJSON the writer of cookjson-cpp is with UTF-16 and MSVC

Writing values from memory
^^^^^^^^^^^^^^^^^^^^^^^^^^

``toJson ()`` is faster than writing the ``Document`` of RapidJSON on 17 of the 18 documents, and on
15 if RapidJSON uses SIMD instructions. On x64, it is faster on 16 with GCC, and on 13 with MSVC.

About the numbers
-----------------

The charts in MB per second are from one computer, an Apple M6 with Apple clang 21, on
2026-12-20. Those for GCC and MSVC are from three runs on shared machines with AMD EPYC and
Intel Xeon processors, with GCC 15.2 and MSVC
19.52. Those runs differ, often by 10 to 30%, so small differences do not mean much.

:source:`benchmarks/README.md <benchmarks/README.md>` has all numbers, also for files and
for finding the tokens only, and explains how to run the benchmarks on your computer.
