# Benchmarks

These compare CookJson with [RapidJSON](https://github.com/Tencent/rapidjson).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCOOKJSON_BUILD_BENCHMARKS=ON
cmake --build build
build/benchmark_rapidjson
build/benchmark_rapidjson_simd      # with the SIMD code of RapidJSON
```

This needs CMake 3.18, and downloads RapidJSON.  To use a copy that you have, add
`-DRAPIDJSON_INCLUDE_DIR=<path>/include`.  JSON files can be given as arguments, and
`-t <milliseconds>` changes the time of each sample.

## Files

Each benchmark is in a file that starts with its description, and has the code for both
libraries.  The files repeat some code, so that each can be read on its own.

| File | Benchmark |
| --- | --- |
| [find_tokens.cpp](find_tokens.cpp) | Check the syntax and count the tokens |
| [get_values.cpp](get_values.cpp) | Get every string and number |
| [read_files.cpp](read_files.cpp) | Get them from a `FILE` or `std::istream` |
| [count_memory.cpp](count_memory.cpp) | Count the memory allocations |

`benchmark.h`, `inputs.cpp`, `measure.cpp` and `main.cpp` have the documents and the
measuring, and do not use either library.

## What is compared

* **Find the tokens** checks the syntax and counts the tokens.  Numbers are not
  converted.
* **Get the values** also gets every string and number.
* CookJson always converts numbers exactly.  **RapidJSON exact** does too, with
  `kParseFullPrecisionFlag`.  **RapidJSON default** can be off in the last digits.
* **RapidJSON in-situ** overwrites the input, so the time includes a copy of it.  It
  converts numbers like the default.
* **RapidJSON pull** is `IterativeParseNext ()`, the closest to the CookJson API.  The
  others call a handler.
* Neither parser checks that strings are valid UTF-8 or UTF-16.
* A new parser is created for each document.  The DOM of RapidJSON is not measured,
  since CookJson has none.

The program first checks that the parsers find the same tokens, text and numbers.

## Results

MB of input per second, so higher is better.  Apple M6, Apple clang 21, `-O3`,
RapidJSON commit `297637bc`, 2026-12-19.  SIMD is NEON.  Each is the fastest of 30
samples, from two runs with `-t 10`.  `large.json` is from the test data, and the other files are from the
RapidJSON repository.

### Charts

![Speed with UTF-8](utf8.svg)

![Speed with UTF-16](utf16.svg)

`charts.py` draws these from the output of the two programs.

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

### GCC and MSVC

How many times as fast as RapidJSON cookjson is at getting the values, with exact numbers
in both.  Above 1, cookjson is faster.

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
