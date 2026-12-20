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
RapidJSON commit `297637bc`, 2026-12-19.  SIMD is NEON.  Each is the fastest of 15
samples.  `large.json` is from the test data, and the other files are from the
RapidJSON repository.

### Charts

![Speed with UTF-8](utf8.svg)

![Speed with UTF-16](utf16.svg)

`charts.py` draws these from the output of the two programs.

### UTF-8, find the tokens

| Input | cookjson | RapidJSON | RapidJSON pull | RapidJSON SIMD |
| --- | ---: | ---: | ---: | ---: |
| one small record | 1546 | 652 | 641 | 909 |
| records | 1439 | 746 | 737 | 1118 |
| records, indented | 1727 | 1065 | 997 | 1436 |
| integers | 940 | 365 | 367 | 368 |
| short decimals | 1131 | 352 | 347 | 356 |
| 17 digit decimals | 2030 | 375 | 376 | 380 |
| short strings | 1469 | 783 | 762 | 758 |
| long strings | 19549 | 492 | 494 | 10246 |
| escaped strings | 1134 | 799 | 772 | 1012 |
| \u escapes | 1490 | 1588 | 1583 | 1393 |
| Chinese strings | 11767 | 551 | 551 | 6342 |
| nested arrays | 489 | 899 | 446 | 964 |
| literals | 820 | 1002 | 949 | 1216 |
| large.json | 1697 | 783 | 726 | 999 |
| sample.json | 10043 | 1780 | 1730 | 5789 |
| alotofkeys.json | 4093 | 820 | 757 | 3044 |
| mixed.json | 2193 | 950 | 863 | 1639 |
| paragraphs.json | 10468 | 529 | 532 | 7730 |

### UTF-8, get the values

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ | RapidJSON exact SIMD | RapidJSON in-situ SIMD |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 1423 | 757 | 811 | 865 | 1025 | 1500 |
| records | 1425 | 847 | 905 | 804 | 1176 | 1313 |
| records, indented | 1709 | 1180 | 1222 | 1090 | 1454 | 1575 |
| integers | 698 | 625 | 829 | 834 | 628 | 863 |
| short decimals | 707 | 718 | 1253 | 1214 | 706 | 1266 |
| 17 digit decimals | 940 | 573 | 1818 | 1793 | 587 | 1835 |
| short strings | 1491 | 778 | 770 | 758 | 751 | 843 |
| long strings | 19770 | 490 | 494 | 1542 | 10269 | 21301 |
| escaped strings | 1121 | 812 | 805 | 802 | 987 | 1161 |
| \u escapes | 1479 | 1553 | 1575 | 1458 | 1423 | 1139 |
| Chinese strings | 11743 | 585 | 585 | 1535 | 6373 | 10369 |
| nested arrays | 420 | 1007 | 868 | 799 | 957 | 755 |
| literals | 825 | 1046 | 1006 | 965 | 1194 | 1244 |
| large.json | 1588 | 981 | 1175 | 1099 | 1272 | 1584 |
| sample.json | 8693 | 1862 | 1950 | 2434 | 6554 | 8168 |
| alotofkeys.json | 4037 | 853 | 831 | 1312 | 2957 | 3592 |
| mixed.json | 2115 | 1003 | 952 | 1200 | 1706 | 1937 |
| paragraphs.json | 10609 | 543 | 541 | 1244 | 7680 | 13564 |

### UTF-16, get the values

RapidJSON has no SIMD code for UTF-16.

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ |
| --- | ---: | ---: | ---: | ---: |
| one small record | 2601 | 1468 | 1600 | 1658 |
| records | 2700 | 1741 | 1865 | 1548 |
| records, indented | 3185 | 2428 | 2533 | 2096 |
| integers | 1408 | 1249 | 1690 | 1632 |
| short decimals | 1428 | 1472 | 2732 | 2412 |
| 17 digit decimals | 1845 | 1119 | 3471 | 3327 |
| short strings | 2602 | 1579 | 1571 | 1204 |
| long strings | 20815 | 1545 | 1548 | 1863 |
| escaped strings | 1958 | 1766 | 1741 | 1510 |
| \u escapes | 2966 | 3724 | 3393 | 3319 |
| Chinese strings | 10036 | 1561 | 1561 | 1664 |
| nested arrays | 832 | 1947 | 1915 | 1904 |
| literals | 1668 | 2491 | 2663 | 2538 |
| large.json | 2776 | 2062 | 2435 | 2066 |
| sample.json | 13052 | 4894 | 5235 | 4843 |
| alotofkeys.json | 6606 | 1817 | 1776 | 1902 |
| mixed.json | 3750 | 2067 | 2124 | 2012 |
| paragraphs.json | 13383 | 1567 | 1566 | 1781 |

### UTF-8, get the values from a FILE or istream

Both use a buffer of 64 KB.  The file is in the cache of the operating system.

| Input | cookjson FILE | RapidJSON FILE | cookjson istream | RapidJSON istream |
| --- | ---: | ---: | ---: | ---: |
| records | 1396 | 772 | 1411 | 799 |
| short decimals | 707 | 600 | 720 | 578 |
| long strings | 13704 | 398 | 15895 | 401 |
