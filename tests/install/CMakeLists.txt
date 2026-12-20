# A project that uses an installed cookjson-cpp.
cmake_minimum_required (VERSION 3.14)
project (InstallTest LANGUAGES CXX)

find_package (cookjson ${VERSION} EXACT REQUIRED)
# the major version is enough
find_package (cookjson 1.0 REQUIRED)

add_executable (install_test main.cpp)
target_link_libraries (install_test PRIVATE cookjson::cookjson)

enable_testing ()
add_test (NAME install_test COMMAND install_test "${VERSION}")
