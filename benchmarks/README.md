# Benchmarks

These compare cookjson-cpp with [RapidJSON](https://github.com/Tencent/rapidjson).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCOOKJSON_BUILD_BENCHMARKS=ON
cmake --build build
build/benchmark_rapidjson
build/benchmark_rapidjson_simd      # with the SIMD code of RapidJSON
```

This needs CMake 3.18, and downloads RapidJSON.  To use a copy that you have, add
`-DRAPIDJSON_INCLUDE_DIR=<path>/include`.  JSON files can be given as arguments, and
`-t <milliseconds>` changes the time of each sample.  `-b writeValues` runs only that
benchmark, and the others have the names of their files in the same style.

## Files

Each benchmark is in a file that starts with its description, and has the code for both
libraries.  The files repeat some code, so that each can be read on its own.

| File | Benchmark |
| --- | --- |
| [find_tokens.cpp](find_tokens.cpp) | Check the syntax and count the tokens |
| [get_values.cpp](get_values.cpp) | Get every string and number |
| [read_files.cpp](read_files.cpp) | Get them from a `FILE` or `std::istream` |
| [build_dom.cpp](build_dom.cpp) | Build a DOM and go through it |
| [write_values.cpp](write_values.cpp) | Write strings and numbers, or a DOM |
| [count_memory.cpp](count_memory.cpp) | Count the memory allocations |

`benchmark.h`, `inputs.cpp`, `measure.cpp` and `main.cpp` have the documents and the
measuring, and do not use either library.

## What is compared

* **Find the tokens** checks the syntax and counts the tokens.  Numbers are not
  converted.
* **Get the values** also gets every string and number.
* cookjson-cpp always converts numbers exactly.  **RapidJSON exact** does too, with
  `kParseFullPrecisionFlag`.  **RapidJSON default** can be off in the last digits.
* **RapidJSON in-situ** overwrites the input, so the time includes a copy of it.  It
  converts numbers like the default.
* **RapidJSON pull** is `IterativeParseNext ()`, the closest to the cookjson-cpp API.  The
  others call a handler.
* **Build a DOM** reads the document into memory, goes through all values, and frees them.
  **RapidJSON malloc** uses `CrtAllocator`.  The default allocator of RapidJSON only frees
  the memory when the whole document is destroyed.  Numbers are exact in all.
* **Write the values** gives the same keys, strings and numbers to both writers, which write
  to a new string in memory.  **Write a DOM** does it from the DOM of each library.  The speed
  is for the size of the output of cookjson-cpp.  cookjson-cpp checks that the calls make a valid
  document, and RapidJSON does not in a release build.
* Neither parser checks that strings are valid UTF-8 or UTF-16, which is an option of both.
* A new parser is created for each document.

The program first checks that the parsers find the same tokens, text and numbers, and that
what the writers write has them too.

## Results

MB of JSON per second, so higher is better.  Apple M6, Apple clang 21, `-O3`,
RapidJSON commit `297637bc`, 2026-12-20.  SIMD is NEON.  Each is the fastest of 30
samples, from two runs with `-t 10`.  `large.json` is from the test data, and the other files
are from the RapidJSON repository.

### Charts

![Speed with UTF-8](utf8.svg)

![Speed with UTF-16](utf16.svg)

`charts.py` draws these from the output of the two programs, and also those for GCC and MSVC
below.

### UTF-8, find the tokens

| Input | cookjson | RapidJSON | RapidJSON pull | RapidJSON SIMD |
| --- | ---: | ---: | ---: | ---: |
| one small record | 1504 | 644 | 641 | 913 |
| records | 1505 | 762 | 728 | 1121 |
| records, indented | 1804 | 1057 | 1013 | 1431 |
| integers | 912 | 358 | 346 | 369 |
| short decimals | 1085 | 354 | 349 | 358 |
| 17 digit decimals | 2003 | 379 | 372 | 376 |
| short strings | 1481 | 784 | 753 | 781 |
| long strings | 17703 | 481 | 481 | 10401 |
| escaped strings | 1193 | 759 | 743 | 1034 |
| \u escapes | 1519 | 1560 | 1546 | 1422 |
| Chinese strings | 11600 | 541 | 538 | 6441 |
| nested arrays | 401 | 958 | 443 | 957 |
| literals | 843 | 1043 | 976 | 1241 |
| large.json | 1717 | 763 | 710 | 1026 |
| sample.json | 10118 | 1858 | 1717 | 5844 |
| alotofkeys.json | 4339 | 835 | 784 | 3059 |
| mixed.json | 2245 | 964 | 858 | 1660 |
| paragraphs.json | 10517 | 521 | 526 | 7718 |

### UTF-8, get the values

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ | RapidJSON exact SIMD | RapidJSON in-situ SIMD |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 1460 | 684 | 776 | 891 | 1004 | 1549 |
| records | 1473 | 866 | 921 | 822 | 1180 | 1336 |
| records, indented | 1754 | 1207 | 1256 | 1121 | 1479 | 1595 |
| integers | 678 | 647 | 871 | 858 | 629 | 851 |
| short decimals | 699 | 717 | 1335 | 1300 | 698 | 1254 |
| 17 digit decimals | 980 | 598 | 1883 | 1867 | 597 | 1890 |
| short strings | 1428 | 763 | 761 | 708 | 768 | 831 |
| long strings | 17283 | 547 | 546 | 1554 | 10406 | 21374 |
| escaped strings | 1162 | 779 | 781 | 880 | 1010 | 1167 |
| \u escapes | 1510 | 1542 | 1540 | 1498 | 1441 | 1139 |
| Chinese strings | 11166 | 702 | 703 | 1673 | 6422 | 10611 |
| nested arrays | 371 | 1009 | 968 | 930 | 964 | 907 |
| literals | 830 | 1104 | 1080 | 1065 | 1253 | 1167 |
| large.json | 1570 | 989 | 1190 | 1108 | 1273 | 1576 |
| sample.json | 8759 | 1892 | 2005 | 2466 | 6541 | 8208 |
| alotofkeys.json | 4281 | 755 | 826 | 1519 | 2939 | 3570 |
| mixed.json | 2151 | 991 | 1019 | 1229 | 1711 | 1931 |
| paragraphs.json | 10377 | 710 | 709 | 1681 | 7829 | 13636 |

### UTF-16, get the values

RapidJSON has no SIMD code for UTF-16.

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ |
| --- | ---: | ---: | ---: | ---: |
| one small record | 2728 | 1463 | 1583 | 1627 |
| records | 2839 | 1767 | 1885 | 1551 |
| records, indented | 3326 | 2485 | 2572 | 2098 |
| integers | 1362 | 1291 | 1755 | 1698 |
| short decimals | 1372 | 1479 | 2635 | 2554 |
| 17 digit decimals | 1915 | 1165 | 3541 | 3415 |
| short strings | 2508 | 1547 | 1542 | 1217 |
| long strings | 21930 | 1528 | 1529 | 1859 |
| escaped strings | 2016 | 1657 | 1646 | 1526 |
| \u escapes | 2900 | 3710 | 3655 | 3279 |
| Chinese strings | 10174 | 1494 | 1496 | 1653 |
| nested arrays | 722 | 1985 | 2022 | 1679 |
| literals | 1629 | 2693 | 2676 | 2589 |
| large.json | 2797 | 2099 | 2441 | 2063 |
| sample.json | 13384 | 4913 | 5182 | 4878 |
| alotofkeys.json | 6924 | 1642 | 1669 | 1894 |
| mixed.json | 3916 | 2108 | 2159 | 2009 |
| paragraphs.json | 13599 | 1529 | 1529 | 1782 |

### UTF-8, get the values from a FILE or istream

Both use a buffer of 64 KB.  The file is in the cache of the operating system.

| Input | cookjson FILE | RapidJSON FILE | cookjson istream | RapidJSON istream |
| --- | ---: | ---: | ---: | ---: |
| records | 1451 | 768 | 1448 | 811 |
| short decimals | 698 | 613 | 688 | 600 |
| long strings | 13401 | 678 | 15455 | 402 |

### UTF-8, build a DOM

From 2026-12-21, with one block of memory for each array and object.

| Input | cookjson | RapidJSON | RapidJSON malloc | RapidJSON SIMD | RapidJSON malloc SIMD |
| --- | ---: | ---: | ---: | ---: | ---: |
| one small record | 793 | 433 | 508 | 528 | 652 |
| records | 768 | 725 | 613 | 946 | 760 |
| records, indented | 957 | 1006 | 853 | 1236 | 996 |
| integers | 552 | 512 | 490 | 507 | 488 |
| short decimals | 567 | 635 | 598 | 634 | 591 |
| 17 digit decimals | 821 | 550 | 537 | 536 | 525 |
| short strings | 684 | 657 | 631 | 601 | 571 |
| long strings | 10869 | 483 | 481 | 8806 | 7649 |
| escaped strings | 728 | 813 | 690 | 873 | 687 |
| \u escapes | 1099 | 1462 | 1416 | 1364 | 1297 |
| Chinese strings | 4993 | 590 | 561 | 5409 | 4193 |
| nested arrays | 109 | 336 | 124 | 335 | 125 |
| literals | 530 | 822 | 733 | 822 | 733 |
| large.json | 869 | 861 | 730 | 1061 | 885 |
| sample.json | 5029 | 1829 | 1614 | 5583 | 4467 |
| alotofkeys.json | 1906 | 834 | 627 | 2383 | 1822 |
| mixed.json | 1228 | 858 | 739 | 1424 | 1190 |
| paragraphs.json | 6293 | 533 | 528 | 6583 | 5717 |

The memory of the DOM, in bytes for each byte of input.  Lower is better.  RapidJSON starts
with a block of 64 KB, which is why the small record needs so much.

| Input | cookjson | RapidJSON | RapidJSON malloc |
| --- | ---: | ---: | ---: |
| one small record | 1.8 | 360.7 | 2.6 |
| records | 1.8 | 2.6 | 2.5 |
| records, indented | 1.3 | 1.8 | 1.8 |
| integers | 1.5 | 2.2 | 2.2 |
| short decimals | 1.7 | 2.6 | 2.6 |
| 17 digit decimals | 0.9 | 1.3 | 1.3 |
| short strings | 1.4 | 1.9 | 1.9 |
| long strings | 1.0 | 1.0 | 1.0 |
| escaped strings | 1.3 | 1.6 | 1.5 |
| \u escapes | 0.8 | 0.6 | 0.6 |
| Chinese strings | 1.1 | 1.2 | 1.1 |
| nested arrays | 7.8 | 11.8 | 11.8 |
| literals | 3.0 | 4.5 | 4.5 |
| large.json | 1.6 | 2.2 | 2.2 |
| sample.json | 0.3 | 0.4 | 0.3 |
| alotofkeys.json | 1.3 | 2.2 | 1.6 |
| mixed.json | 1.3 | 4.3 | 1.7 |
| paragraphs.json | 1.0 | 1.9 | 1.1 |

### UTF-8, write the values

![Writer, speed with UTF-8](write-utf8.svg)

| Input | cookjson | RapidJSON | RapidJSON SIMD |
| --- | ---: | ---: | ---: |
| one small record | 1437 | 755 | 1196 |
| records | 1852 | 1340 | 1687 |
| records, indented | 1862 | 1359 | 1723 |
| integers | 1124 | 1094 | 1085 |
| short decimals | 376 | 337 | 339 |
| 17 digit decimals | 869 | 604 | 605 |
| short strings | 1633 | 1658 | 1562 |
| long strings | 12131 | 2799 | 20299 |
| escaped strings | 2369 | 1499 | 1266 |
| \u escapes | 3865 | 1489 | 4429 |
| Chinese strings | 8737 | 2680 | 10497 |
| nested arrays | 690 | 694 | 688 |
| literals | 963 | 850 | 833 |
| large.json | 1964 | 1404 | 1660 |
| sample.json | 2883 | 1713 | 2294 |
| alotofkeys.json | 5750 | 2019 | 4025 |
| mixed.json | 2623 | 1205 | 2016 |
| paragraphs.json | 9851 | 1892 | 8491 |

### UTF-16, write the values

![Writer, speed with UTF-16](write-utf16.svg)

| Input | cookjson | RapidJSON |
| --- | ---: | ---: |
| one small record | 2795 | 2119 |
| records | 3303 | 3391 |
| records, indented | 3296 | 3491 |
| integers | 2128 | 1923 |
| short decimals | 814 | 639 |
| 17 digit decimals | 1737 | 1143 |
| short strings | 2727 | 2658 |
| long strings | 12291 | 6058 |
| escaped strings | 3207 | 3212 |
| \u escapes | 4391 | 4564 |
| Chinese strings | 8079 | 5028 |
| nested arrays | 1317 | 1372 |
| literals | 1917 | 1866 |
| large.json | 3406 | 4072 |
| sample.json | 3636 | 2628 |
| alotofkeys.json | 7471 | 5198 |
| mixed.json | 4528 | 3882 |
| paragraphs.json | 10383 | 5055 |

### UTF-8, write a DOM

| Input | cookjson | RapidJSON | RapidJSON SIMD |
| --- | ---: | ---: | ---: |
| one small record | 1363 | 975 | 1133 |
| records | 1747 | 1258 | 1704 |
| records, indented | 1783 | 1305 | 1746 |
| integers | 898 | 1018 | 1012 |
| short decimals | 400 | 330 | 329 |
| 17 digit decimals | 758 | 594 | 590 |
| short strings | 1485 | 1388 | 1449 |
| long strings | 11882 | 2842 | 23726 |
| escaped strings | 2249 | 1408 | 1229 |
| \u escapes | 3523 | 1149 | 2453 |
| Chinese strings | 8474 | 2674 | 11777 |
| nested arrays | 519 | 453 | 462 |
| literals | 1136 | 773 | 771 |
| large.json | 1844 | 1203 | 1667 |
| sample.json | 2913 | 1194 | 2487 |
| alotofkeys.json | 5451 | 1347 | 3064 |
| mixed.json | 2437 | 1265 | 2138 |
| paragraphs.json | 9369 | 2335 | 8614 |

### GCC and MSVC

How many times as fast as RapidJSON cookjson is at getting the values, with exact numbers
in both.  Above 1, cookjson is faster.  In the charts, the dot is the median of three runs, and
the line goes from the lowest to the highest.

![GCC, UTF-8](utf8-gcc.svg)

![MSVC, UTF-8](utf8-msvc.svg)

![GCC, UTF-16](utf16-gcc.svg)

![MSVC, UTF-16](utf16-msvc.svg)

| Input | GCC | GCC, SIMD | MSVC | MSVC, SIMD | GCC, UTF-16 | MSVC, UTF-16 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 1.18 | 1.29 | 1.40 | 1.17 | 1.00 | 1.26 |
| records | 1.61 | 1.71 | 1.35 | 1.22 | 1.22 | 1.31 |
| records, indented | 1.31 | 1.46 | 1.19 | 1.13 | 1.07 | 1.14 |
| integers | 1.02 | 1.01 | 1.37 | 1.38 | 0.95 | 1.32 |
| short decimals | 0.87 | 0.93 | 0.93 | 0.95 | 0.93 | 0.93 |
| 17 digit decimals | 1.81 | 1.77 | 1.75 | 1.73 | 1.82 | 1.63 |
| short strings | 2.01 | 2.53 | 1.58 | 1.66 | 1.25 | 1.30 |
| long strings | 4.40 | 0.62 | 10.51 | 0.75 | 2.11 | 5.45 |
| escaped strings | 2.03 | 2.45 | 0.99 | 1.00 | 1.20 | 1.17 |
| \u escapes | 0.91 | 1.00 | 1.19 | 1.18 | 0.69 | 1.12 |
| Chinese strings | 3.52 | 0.82 | 6.92 | 1.05 | 1.77 | 2.69 |
| nested arrays | 0.98 | 1.07 | 0.43 | 0.59 | 1.02 | 0.40 |
| literals | 1.06 | 1.11 | 0.96 | 1.12 | 1.04 | 0.91 |
| large.json | 1.08 | 1.23 | 1.01 | 0.96 | 0.90 | 0.94 |
| sample.json | 3.30 | 1.23 | 2.33 | 1.19 | 2.19 | 1.71 |
| alotofkeys.json | 2.16 | 1.41 | 2.84 | 0.99 | 1.51 | 2.12 |
| mixed.json | 1.42 | 1.30 | 1.50 | 1.13 | 1.12 | 1.35 |
| paragraphs.json | 3.46 | 0.55 | 6.20 | 0.67 | 1.80 | 3.70 |

GCC 15.2 on Linux and MSVC 19.52 on Windows, x64, with the release build of CMake, `-t 20`,
2026-12-20.  SIMD is SSE4.2.  Each is the median of three runs on shared machines of GitHub,
with AMD EPYC and Intel Xeon processors.  The runs differ, often by 10 to 30%, so small differences
do not mean much.

### GCC and MSVC, write the values

The same for the writer.

![Writer, GCC, UTF-8](write-utf8-gcc.svg)

![Writer, MSVC, UTF-8](write-utf8-msvc.svg)

![Writer, GCC, UTF-16](write-utf16-gcc.svg)

![Writer, MSVC, UTF-16](write-utf16-msvc.svg)

| Input | GCC | GCC, SIMD | MSVC | MSVC, SIMD | GCC, UTF-16 | MSVC, UTF-16 | GCC, DOM | MSVC, DOM |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 2.52 | 2.04 | 1.64 | 1.46 | 1.43 | 1.70 | 2.17 | 1.26 |
| records | 1.76 | 1.60 | 1.45 | 1.32 | 1.13 | 1.07 | 1.58 | 1.03 |
| records, indented | 1.78 | 1.63 | 1.51 | 1.38 | 1.18 | 1.08 | 1.60 | 1.06 |
| integers | 0.94 | 0.92 | 0.72 | 0.73 | 1.10 | 0.83 | 0.90 | 0.57 |
| short decimals | 1.24 | 1.24 | 1.04 | 1.04 | 1.21 | 1.11 | 1.23 | 0.97 |
| 17 digit decimals | 1.35 | 1.34 | 1.19 | 1.18 | 1.35 | 1.14 | 1.35 | 1.11 |
| short strings | 1.58 | 1.68 | 1.11 | 1.33 | 1.03 | 0.96 | 1.34 | 0.91 |
| long strings | 2.70 | 0.45 | 3.17 | 0.77 | 1.59 | 1.29 | 2.67 | 3.09 |
| escaped strings | 2.15 | 2.38 | 2.06 | 1.72 | 1.13 | 1.16 | 1.87 | 1.73 |
| \u escapes | 3.08 | 1.21 | 1.90 | 0.70 | 0.92 | 1.47 | 1.81 | 1.35 |
| Chinese strings | 1.96 | 0.76 | 2.80 | 1.04 | 1.22 | 2.28 | 1.99 | 2.46 |
| nested arrays | 1.09 | 1.13 | 0.54 | 0.62 | 1.03 | 0.60 | 0.19 | 0.26 |
| literals | 1.05 | 1.06 | 0.91 | 0.91 | 1.01 | 0.88 | 1.09 | 0.75 |
| large.json | 1.66 | 1.67 | 1.51 | 1.42 | 1.05 | 1.20 | 1.51 | 1.10 |
| sample.json | 1.77 | 2.14 | 1.93 | 1.78 | 2.48 | 2.73 | 1.62 | 1.45 |
| alotofkeys.json | 2.40 | 0.90 | 3.49 | 0.97 | 1.63 | 2.04 | 1.91 | 2.51 |
| mixed.json | 2.20 | 1.82 | 1.75 | 1.40 | 1.34 | 1.46 | 1.61 | 1.09 |
| paragraphs.json | 2.68 | 0.55 | 4.10 | 0.81 | 1.60 | 2.55 | 2.60 | 3.68 |

These are from the same runs as above.

The DOM of nested arrays is slow since each small array has its own memory, so going through
it has to wait for the memory.  RapidJSON has them next to each other.
