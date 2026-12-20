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
RapidJSON commit `297637bc`, 2026-12-19.  SIMD is NEON.  Each is the fastest of 30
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
| one small record | 1536 | 693 | 649 | 939 |
| records | 1520 | 783 | 746 | 1138 |
| records, indented | 1813 | 1100 | 1029 | 1472 |
| integers | 907 | 364 | 362 | 369 |
| short decimals | 1157 | 350 | 354 | 357 |
| 17 digit decimals | 2016 | 379 | 379 | 377 |
| short strings | 1522 | 811 | 790 | 785 |
| long strings | 17717 | 489 | 496 | 10410 |
| escaped strings | 1156 | 794 | 782 | 1035 |
| \u escapes | 1537 | 1623 | 1590 | 1463 |
| Chinese strings | 11858 | 550 | 548 | 6435 |
| nested arrays | 415 | 998 | 451 | 955 |
| literals | 831 | 1034 | 952 | 1280 |
| large.json | 1775 | 796 | 717 | 1022 |
| sample.json | 9993 | 1870 | 1723 | 5843 |
| alotofkeys.json | 4224 | 888 | 765 | 3103 |
| mixed.json | 2230 | 975 | 868 | 1665 |
| paragraphs.json | 10415 | 522 | 531 | 7768 |

### UTF-8, get the values

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ | RapidJSON exact SIMD | RapidJSON in-situ SIMD |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 1443 | 673 | 720 | 857 | 1024 | 1580 |
| records | 1488 | 861 | 904 | 818 | 1198 | 1331 |
| records, indented | 1739 | 1204 | 1247 | 1117 | 1485 | 1588 |
| integers | 679 | 642 | 885 | 870 | 634 | 878 |
| short decimals | 682 | 725 | 1323 | 1289 | 710 | 1306 |
| 17 digit decimals | 915 | 598 | 1901 | 1873 | 597 | 1910 |
| short strings | 1487 | 769 | 770 | 710 | 768 | 850 |
| long strings | 17601 | 547 | 550 | 1543 | 10408 | 20777 |
| escaped strings | 1172 | 700 | 700 | 863 | 1017 | 1174 |
| \u escapes | 1550 | 1567 | 1560 | 1520 | 1444 | 1185 |
| Chinese strings | 11701 | 549 | 547 | 1634 | 6445 | 10632 |
| nested arrays | 393 | 981 | 985 | 874 | 960 | 906 |
| literals | 815 | 1081 | 1047 | 1025 | 1266 | 1244 |
| large.json | 1585 | 994 | 1186 | 1129 | 1290 | 1583 |
| sample.json | 8675 | 1856 | 1986 | 2472 | 6691 | 8206 |
| alotofkeys.json | 4342 | 674 | 684 | 1337 | 3009 | 3564 |
| mixed.json | 2161 | 1012 | 1029 | 1236 | 1723 | 1934 |
| paragraphs.json | 10386 | 557 | 556 | 1262 | 7836 | 13395 |

### UTF-16, get the values

RapidJSON has no SIMD code for UTF-16.

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ |
| --- | ---: | ---: | ---: | ---: |
| one small record | 2718 | 1455 | 1586 | 1849 |
| records | 2839 | 1777 | 1893 | 1554 |
| records, indented | 3346 | 2475 | 2591 | 2105 |
| integers | 1351 | 1286 | 1715 | 1709 |
| short decimals | 1302 | 1482 | 2597 | 2516 |
| 17 digit decimals | 1859 | 1182 | 3568 | 3432 |
| short strings | 2546 | 1548 | 1561 | 1210 |
| long strings | 21938 | 1529 | 1529 | 1858 |
| escaped strings | 2031 | 1658 | 1674 | 1526 |
| \u escapes | 3039 | 3809 | 3625 | 3392 |
| Chinese strings | 9665 | 1494 | 1508 | 1650 |
| nested arrays | 773 | 1978 | 1950 | 1895 |
| literals | 1626 | 2700 | 2822 | 2551 |
| large.json | 2826 | 2107 | 2478 | 2083 |
| sample.json | 13264 | 4895 | 5229 | 4890 |
| alotofkeys.json | 6925 | 1631 | 1659 | 1896 |
| mixed.json | 3919 | 2114 | 2169 | 2008 |
| paragraphs.json | 13699 | 1530 | 1531 | 1781 |

### UTF-8, get the values from a FILE or istream

Both use a buffer of 64 KB.  The file is in the cache of the operating system.

| Input | cookjson FILE | RapidJSON FILE | cookjson istream | RapidJSON istream |
| --- | ---: | ---: | ---: | ---: |
| records | 1435 | 793 | 1446 | 796 |
| short decimals | 658 | 592 | 666 | 586 |
| long strings | 13312 | 414 | 15363 | 410 |

### UTF-8, build a DOM

| Input | cookjson | RapidJSON | RapidJSON malloc | RapidJSON SIMD | RapidJSON malloc SIMD |
| --- | ---: | ---: | ---: | ---: | ---: |
| one small record | 689 | 461 | 529 | 570 | 664 |
| records | 683 | 749 | 631 | 963 | 792 |
| records, indented | 894 | 1041 | 878 | 1250 | 1031 |
| integers | 506 | 528 | 504 | 521 | 506 |
| short decimals | 507 | 656 | 612 | 643 | 608 |
| 17 digit decimals | 762 | 561 | 554 | 566 | 549 |
| short strings | 642 | 692 | 665 | 623 | 600 |
| long strings | 11722 | 488 | 485 | 8947 | 7825 |
| escaped strings | 723 | 836 | 706 | 911 | 700 |
| \u escapes | 1048 | 1529 | 1441 | 1382 | 1302 |
| Chinese strings | 5132 | 595 | 564 | 5535 | 4423 |
| nested arrays | 64 | 341 | 128 | 337 | 122 |
| literals | 485 | 868 | 754 | 851 | 750 |
| large.json | 828 | 900 | 745 | 1083 | 925 |
| sample.json | 4390 | 1830 | 1682 | 5732 | 4591 |
| alotofkeys.json | 1845 | 855 | 743 | 2485 | 1875 |
| mixed.json | 1109 | 862 | 753 | 1459 | 1237 |
| paragraphs.json | 6550 | 539 | 530 | 6730 | 5879 |

Both runs of this used `-t 5`.

The memory of the DOM, in bytes for each byte of input.  Lower is better.  RapidJSON starts
with a block of 64 KB, which is why the small record needs so much.

| Input | cookjson | RapidJSON | RapidJSON malloc |
| --- | ---: | ---: | ---: |
| one small record | 2.3 | 360.7 | 2.6 |
| records | 2.4 | 2.6 | 2.5 |
| records, indented | 1.6 | 1.8 | 1.8 |
| integers | 1.5 | 2.2 | 2.2 |
| short decimals | 1.7 | 2.6 | 2.6 |
| 17 digit decimals | 0.9 | 1.3 | 1.3 |
| short strings | 1.6 | 1.9 | 1.9 |
| long strings | 1.0 | 1.0 | 1.0 |
| escaped strings | 1.9 | 1.6 | 1.5 |
| \u escapes | 1.2 | 0.6 | 0.6 |
| Chinese strings | 1.2 | 1.2 | 1.1 |
| nested arrays | 23.5 | 11.8 | 11.8 |
| literals | 3.0 | 4.5 | 4.5 |
| large.json | 2.0 | 2.2 | 2.2 |
| sample.json | 0.4 | 0.4 | 0.3 |
| alotofkeys.json | 1.6 | 2.2 | 1.6 |
| mixed.json | 1.6 | 4.3 | 1.7 |
| paragraphs.json | 1.1 | 1.9 | 1.1 |

### UTF-8, write the values

Measured on 2026-12-20, from two runs with `-b writeValues -t 5`, as are the next two.

![Writer, speed with UTF-8](write-utf8.svg)

| Input | cookjson | RapidJSON | RapidJSON SIMD |
| --- | ---: | ---: | ---: |
| one small record | 1440 | 726 | 1129 |
| records | 1892 | 1057 | 1683 |
| records, indented | 1928 | 1063 | 1729 |
| integers | 1084 | 1072 | 1068 |
| short decimals | 401 | 339 | 335 |
| 17 digit decimals | 827 | 602 | 594 |
| short strings | 1589 | 1635 | 1510 |
| long strings | 11740 | 2774 | 20319 |
| escaped strings | 1756 | 1450 | 1259 |
| \u escapes | 3855 | 2153 | 4357 |
| Chinese strings | 8604 | 2612 | 10474 |
| nested arrays | 718 | 684 | 673 |
| literals | 929 | 825 | 820 |
| large.json | 1937 | 1549 | 1646 |
| sample.json | 2861 | 1693 | 2242 |
| alotofkeys.json | 5515 | 1257 | 4060 |
| mixed.json | 2587 | 1168 | 2001 |
| paragraphs.json | 9499 | 1863 | 8576 |

### UTF-16, write the values

![Writer, speed with UTF-16](write-utf16.svg)

| Input | cookjson | RapidJSON |
| --- | ---: | ---: |
| one small record | 2514 | 2098 |
| records | 3068 | 3321 |
| records, indented | 3067 | 3402 |
| integers | 1809 | 1834 |
| short decimals | 800 | 632 |
| 17 digit decimals | 1673 | 1131 |
| short strings | 2452 | 2686 |
| long strings | 12244 | 6052 |
| escaped strings | 2487 | 3211 |
| \u escapes | 3689 | 4501 |
| Chinese strings | 7621 | 3770 |
| nested arrays | 885 | 1348 |
| literals | 1450 | 1809 |
| large.json | 3157 | 4016 |
| sample.json | 3331 | 2626 |
| alotofkeys.json | 7020 | 5146 |
| mixed.json | 3965 | 3909 |
| paragraphs.json | 9694 | 5336 |

### UTF-8, write a DOM

| Input | cookjson | RapidJSON | RapidJSON SIMD |
| --- | ---: | ---: | ---: |
| one small record | 1358 | 962 | 1148 |
| records | 1725 | 1330 | 1677 |
| records, indented | 1728 | 1353 | 1717 |
| integers | 877 | 1011 | 1003 |
| short decimals | 359 | 329 | 331 |
| 17 digit decimals | 724 | 586 | 591 |
| short strings | 1475 | 1253 | 1460 |
| long strings | 11716 | 2753 | 23814 |
| escaped strings | 1691 | 1352 | 1216 |
| \u escapes | 3536 | 1267 | 2451 |
| Chinese strings | 8245 | 2767 | 11988 |
| nested arrays | 490 | 459 | 463 |
| literals | 1091 | 766 | 764 |
| large.json | 1787 | 1164 | 1657 |
| sample.json | 2929 | 1216 | 2464 |
| alotofkeys.json | 5268 | 1347 | 3062 |
| mixed.json | 2319 | 1402 | 2132 |
| paragraphs.json | 9001 | 2313 | 8522 |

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
| one small record | 1.19 | 1.21 | 1.34 | 1.15 | 0.95 | 1.24 |
| records | 1.41 | 1.42 | 1.35 | 1.16 | 1.11 | 1.24 |
| records, indented | 1.18 | 1.24 | 1.26 | 1.10 | 0.98 | 1.13 |
| integers | 0.97 | 0.97 | 1.26 | 1.33 | 0.90 | 1.17 |
| short decimals | 0.87 | 0.88 | 0.97 | 0.96 | 0.87 | 0.90 |
| 17 digit decimals | 1.66 | 1.66 | 1.83 | 1.94 | 1.64 | 1.71 |
| short strings | 1.88 | 2.28 | 1.63 | 1.74 | 1.19 | 1.29 |
| long strings | 4.63 | 0.47 | 7.94 | 0.76 | 2.31 | 4.00 |
| escaped strings | 1.73 | 2.03 | 1.11 | 1.14 | 1.06 | 1.23 |
| \u escapes | 1.07 | 1.15 | 1.13 | 1.19 | 0.70 | 0.91 |
| Chinese strings | 3.58 | 0.66 | 5.30 | 1.03 | 1.75 | 2.32 |
| nested arrays | 0.80 | 0.97 | 0.42 | 0.56 | 0.73 | 0.42 |
| literals | 1.00 | 1.04 | 0.94 | 1.07 | 1.00 | 0.90 |
| large.json | 0.97 | 1.04 | 0.99 | 0.92 | 0.82 | 0.94 |
| sample.json | 3.48 | 1.21 | 3.23 | 1.24 | 2.50 | 2.04 |
| alotofkeys.json | 1.99 | 1.16 | 2.51 | 1.00 | 1.51 | 1.93 |
| mixed.json | 1.40 | 1.22 | 1.50 | 1.09 | 1.14 | 1.38 |
| paragraphs.json | 3.64 | 0.55 | 5.25 | 0.67 | 2.00 | 3.05 |

GCC 15.2 on Linux and MSVC 19.52 on Windows, x64, with the release build of CMake, `-t 40`,
2026-12-20.  SIMD is SSE4.2.  Each is the median of three runs on shared machines of GitHub,
all with an AMD EPYC processor.  The runs differ, often by 10 to 30%, so small differences
do not mean much.

### GCC and MSVC, write the values

The same for the writer.

![Writer, GCC, UTF-8](write-utf8-gcc.svg)

![Writer, MSVC, UTF-8](write-utf8-msvc.svg)

![Writer, GCC, UTF-16](write-utf16-gcc.svg)

![Writer, MSVC, UTF-16](write-utf16-msvc.svg)

| Input | GCC | GCC, SIMD | MSVC | MSVC, SIMD | GCC, UTF-16 | MSVC, UTF-16 | GCC, DOM | MSVC, DOM |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 2.03 | 2.01 | 1.32 | 1.29 | 1.21 | 1.51 | 1.76 | 1.07 |
| records | 1.80 | 1.64 | 1.12 | 0.85 | 0.99 | 1.09 | 1.63 | 0.98 |
| records, indented | 1.84 | 1.68 | 1.56 | 1.28 | 0.99 | 1.03 | 1.65 | 1.05 |
| integers | 0.97 | 1.00 | 0.77 | 0.79 | 1.02 | 0.98 | 0.99 | 0.65 |
| short decimals | 1.27 | 1.22 | 1.11 | 1.10 | 1.25 | 1.17 | 1.27 | 1.05 |
| 17 digit decimals | 1.43 | 1.42 | 1.28 | 1.28 | 1.33 | 1.28 | 1.39 | 1.22 |
| short strings | 1.37 | 1.48 | 1.15 | 1.25 | 1.00 | 1.03 | 1.17 | 1.05 |
| long strings | 3.66 | 0.57 | 2.35 | 0.86 | 1.49 | 1.14 | 3.31 | 2.42 |
| escaped strings | 1.65 | 1.84 | 1.30 | 1.40 | 0.94 | 1.08 | 1.50 | 1.14 |
| \u escapes | 3.02 | 1.02 | 1.91 | 0.58 | 0.82 | 0.89 | 1.64 | 1.23 |
| Chinese strings | 3.12 | 0.89 | 1.47 | 0.98 | 1.09 | 1.46 | 2.61 | 1.68 |
| nested arrays | 0.87 | 0.86 | 0.67 | 0.68 | 0.75 | 0.74 | 0.20 | 0.29 |
| literals | 1.08 | 1.11 | 0.82 | 0.83 | 1.00 | 0.82 | 1.08 | 0.86 |
| large.json | 1.76 | 1.75 | 1.49 | 1.32 | 1.01 | 1.15 | 1.72 | 0.95 |
| sample.json | 2.34 | 2.12 | 1.68 | 1.83 | 2.56 | 2.94 | 1.84 | 1.42 |
| alotofkeys.json | 3.98 | 0.93 | 2.24 | 0.88 | 1.36 | 1.70 | 3.00 | 1.83 |
| mixed.json | 2.54 | 1.70 | 1.72 | 1.28 | 1.04 | 1.43 | 1.83 | 1.04 |
| paragraphs.json | 3.39 | 0.77 | 2.89 | 0.96 | 1.39 | 2.22 | 3.12 | 2.74 |

The compilers are the same as above, with `-b writeValues -t 20`, 2026-12-20.  These runs were on
machines with AMD EPYC and Intel Xeon processors, so they differ more.

The DOM of nested arrays is slow since each small array has its own memory, so going through
it has to wait for the memory.  RapidJSON has them next to each other.
