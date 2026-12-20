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

- With UTF-8, cookjson-cpp is faster on 14 of the 18 documents, and on 15 of them if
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

With UTF-8, cookjson-cpp is faster on 14 of the 18 documents with both compilers. If RapidJSON
uses SIMD instructions, it is 12 with GCC and 13 with MSVC, since RapidJSON is then faster with
long strings.

With UTF-16, cookjson-cpp is faster on 10 of the 18 documents with GCC, and on 13 with MSVC.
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
     - 1.19
     - 1.21
     - 1.34
     - 1.15
   * - records
     - 1.41
     - 1.42
     - 1.35
     - 1.16
   * - records, indented
     - 1.18
     - 1.24
     - 1.26
     - 1.10
   * - integers
     - 0.97
     - 0.97
     - 1.26
     - 1.33
   * - short decimals
     - 0.87
     - 0.88
     - 0.97
     - 0.96
   * - 17 digit decimals
     - 1.66
     - 1.66
     - 1.83
     - 1.94
   * - short strings
     - 1.88
     - 2.28
     - 1.63
     - 1.74
   * - long strings
     - 4.63
     - 0.47
     - 7.94
     - 0.76
   * - escaped strings
     - 1.73
     - 2.03
     - 1.11
     - 1.14
   * - ``\u`` escapes
     - 1.07
     - 1.15
     - 1.13
     - 1.19
   * - Chinese strings
     - 3.58
     - 0.66
     - 5.30
     - 1.03
   * - nested arrays
     - 0.80
     - 0.97
     - 0.42
     - 0.56
   * - literals
     - 1.00
     - 1.04
     - 0.94
     - 1.07
   * - large.json
     - 0.97
     - 1.04
     - 0.99
     - 0.92
   * - sample.json
     - 3.48
     - 1.21
     - 3.23
     - 1.24
   * - alotofkeys.json
     - 1.99
     - 1.16
     - 2.51
     - 1.00
   * - mixed.json
     - 1.40
     - 1.22
     - 1.50
     - 1.09
   * - paragraphs.json
     - 3.64
     - 0.55
     - 5.25
     - 0.67

.. _performance-dom:

Reading values into memory
^^^^^^^^^^^^^^^^^^^^^^^^^^

Building a ``JsonValue``, going through it and freeing it is faster than with the ``Document``
of RapidJSON on 8 of the 18 documents, and on 4 if RapidJSON uses SIMD instructions. Both have
exact numbers.

- cookjson-cpp is much faster with long strings, and RapidJSON with small nested arrays (about
  5 times). With records, RapidJSON is 10 to 20% faster.
- RapidJSON takes memory in large blocks, and frees it only when the whole document is
  destroyed. With an allocator that can free single values, as in cookjson-cpp, cookjson-cpp
  is faster on 13 of the 18.
- cookjson-cpp needs less memory for most documents, but twice as much for small nested arrays.

.. _performance-writer:

Writing
-------

Both libraries get the same keys, strings and numbers, and write them to a string in memory.

In short:

- With UTF-8, ``JsonWriter`` is faster on 17 of the 18 documents, and on 15 if RapidJSON uses
  SIMD instructions. RapidJSON with SIMD is faster with long strings.
- With UTF-16, it is faster on 9 of the 18. RapidJSON is faster with short strings and brackets.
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
     - 16 of 18
     - 12 of 18
     - 12 of 18
   * - MSVC
     - 15 of 18
     - 9 of 18
     - 14 of 18

RapidJSON is faster there with documents that are mostly brackets. With MSVC, it is also faster
with integers and literals. The charts are read as :ref:`those of the reader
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
2026-12-19 for reading and 2026-12-20 for writing. Those for GCC and MSVC are from three runs on
shared machines with AMD EPYC processors (for writing, also Intel Xeon), with GCC 15.2 and MSVC
19.52. Those runs differ, often by 10 to 30%, so small differences do not mean much.

:source:`benchmarks/README.md <benchmarks/README.md>` has all numbers, also for files and
for finding the tokens only, and explains how to run the benchmarks on your computer.
