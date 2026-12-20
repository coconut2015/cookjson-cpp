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

### UTF-8, find the tokens

| Input | cookjson | RapidJSON | RapidJSON pull | RapidJSON SIMD |
| --- | ---: | ---: | ---: | ---: |
| one small record | 1417 | 704 | 657 | 932 |
| records | 1400 | 757 | 749 | 1135 |
| records, indented | 1188 | 1092 | 1044 | 1473 |
| integers | 960 | 369 | 367 | 369 |
| short decimals | 934 | 355 | 355 | 342 |
| 17 digit decimals | 1823 | 378 | 377 | 374 |
| short strings | 1290 | 814 | 798 | 798 |
| long strings | 3331 | 495 | 493 | 10373 |
| escaped strings | 945 | 811 | 797 | 1026 |
| \u escapes | 958 | 1623 | 1615 | 1440 |
| Chinese strings | 3326 | 554 | 555 | 6394 |
| nested arrays | 367 | 1007 | 461 | 983 |
| literals | 680 | 1058 | 973 | 1142 |
| large.json | 1512 | 782 | 732 | 1023 |
| sample.json | 911 | 1864 | 1731 | 5825 |
| alotofkeys.json | 2599 | 920 | 758 | 3102 |
| mixed.json | 1426 | 971 | 881 | 1665 |
| paragraphs.json | 2777 | 525 | 532 | 7762 |

### UTF-8, get the values

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ | RapidJSON exact SIMD | RapidJSON in-situ SIMD |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| one small record | 1325 | 787 | 827 | 936 | 1041 | 1527 |
| records | 1258 | 870 | 927 | 815 | 1214 | 1341 |
| records, indented | 1161 | 1213 | 1256 | 1176 | 1496 | 1592 |
| integers | 615 | 650 | 904 | 880 | 649 | 861 |
| short decimals | 687 | 737 | 1433 | 1294 | 719 | 1310 |
| 17 digit decimals | 370 | 596 | 1973 | 1879 | 596 | 1908 |
| short strings | 1211 | 814 | 810 | 711 | 779 | 838 |
| long strings | 3326 | 496 | 492 | 2042 | 10414 | 21464 |
| escaped strings | 932 | 824 | 832 | 811 | 1036 | 1144 |
| \u escapes | 928 | 1641 | 1632 | 1488 | 1407 | 1154 |
| Chinese strings | 3337 | 580 | 585 | 1553 | 6394 | 10605 |
| nested arrays | 354 | 990 | 991 | 1025 | 890 | 990 |
| literals | 667 | 1051 | 1046 | 1044 | 1123 | 1239 |
| large.json | 1367 | 1013 | 1213 | 1179 | 1296 | 1588 |
| sample.json | 865 | 1935 | 2029 | 2433 | 6683 | 8225 |
| alotofkeys.json | 2501 | 852 | 834 | 1326 | 3034 | 3579 |
| mixed.json | 1405 | 1027 | 968 | 1229 | 1736 | 1932 |
| paragraphs.json | 2771 | 541 | 541 | 1259 | 7796 | 13750 |

### UTF-16, get the values

RapidJSON has no SIMD code for UTF-16.

| Input | cookjson | RapidJSON exact | RapidJSON default | RapidJSON in-situ |
| --- | ---: | ---: | ---: | ---: |
| one small record | 2604 | 1469 | 1624 | 1803 |
| records | 2518 | 1771 | 1910 | 1559 |
| records, indented | 2288 | 2450 | 2593 | 2107 |
| integers | 1206 | 1277 | 1781 | 1676 |
| short decimals | 1349 | 1512 | 2544 | 2445 |
| 17 digit decimals | 731 | 1156 | 3438 | 3427 |
| short strings | 2047 | 1639 | 1623 | 1205 |
| long strings | 6638 | 1548 | 1548 | 1859 |
| escaped strings | 1857 | 1793 | 1788 | 1522 |
| \u escapes | 2013 | 3828 | 3405 | 3294 |
| Chinese strings | 5055 | 1565 | 1561 | 1656 |
| nested arrays | 617 | 2017 | 1762 | 1903 |
| literals | 1064 | 2739 | 2610 | 2545 |
| large.json | 2358 | 2114 | 2484 | 2085 |
| sample.json | 1611 | 4891 | 5262 | 4870 |
| alotofkeys.json | 4884 | 1807 | 1825 | 1905 |
| mixed.json | 2771 | 2112 | 2171 | 2010 |
| paragraphs.json | 5527 | 1567 | 1566 | 1780 |

### UTF-8, get the values from a FILE or istream

Both use a buffer of 64 KB.  The file is in the cache of the operating system.

| Input | cookjson FILE | RapidJSON FILE | cookjson istream | RapidJSON istream |
| --- | ---: | ---: | ---: | ---: |
| records | 1155 | 791 | 1189 | 814 |
| short decimals | 691 | 605 | 694 | 603 |
| long strings | 2900 | 399 | 2983 | 404 |
