Performance
===========

How fast cookjson-cpp is, compared with `RapidJSON
<https://github.com/Tencent/rapidjson>`__. Both get every string and number of a document,
with exact numbers.

In short:

- With UTF-8, cookjson-cpp is faster on 14 of the 18 documents, and on 16 of them if
  RapidJSON uses SIMD instructions. cookjson-cpp does not need those.
- RapidJSON is faster with documents that are mostly brackets (*nested arrays*) or
  ``true``, ``false`` and ``null`` (*literals*).
- They are about the same with short decimals and ``\u`` escapes.
- The default mode of RapidJSON is faster with decimals, but can be wrong in the last
  digits.

UTF-8
-----

Further right is faster. The scale is logarithmic.

.. image:: ../../benchmarks/utf8.svg
   :alt: Speed of cookjson-cpp and RapidJSON with UTF-8

UTF-16
------

.. image:: ../../benchmarks/utf16.svg
   :alt: Speed of cookjson-cpp and RapidJSON with UTF-16

About the numbers
-----------------

They are from one computer, an Apple M6 with Apple clang 21, on 2026-12-19. Other
computers and compilers give other results.

They were measured before the benchmark was split into several files. The program of today
gives lower numbers for cookjson-cpp with some documents, most of all *nested arrays*.

:source:`benchmarks/README.md <benchmarks/README.md>` has all numbers, also for files and
for finding the tokens only, and explains how to run the benchmarks on your computer.
