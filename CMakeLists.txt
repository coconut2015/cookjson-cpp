cmake_minimum_required (VERSION 3.14)

project (CookJson VERSION 0.1.0 LANGUAGES CXX)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	set (COOKJSON_IS_TOP_LEVEL ON)
else ()
	set (COOKJSON_IS_TOP_LEVEL OFF)
endif ()

option (COOKJSON_BUILD_TESTS
	"Build the CookJson tests and examples."
	${COOKJSON_IS_TOP_LEVEL})

# Use cookmem from the parent project or an installed copy if there is one,
# and download it otherwise.
if (NOT TARGET cookmem::cookmem)
	find_package (cookmem 1.6 QUIET)
endif ()
if (NOT TARGET cookmem::cookmem)
	include (FetchContent)
	FetchContent_Declare (cookmem
		GIT_REPOSITORY https://github.com/coconut2015/cookmem.git
		GIT_TAG        v1.6.0)
	FetchContent_MakeAvailable (cookmem)
endif ()

# CookJson is header-only.
add_library (cookjson INTERFACE)
add_library (cookjson::cookjson ALIAS cookjson)
target_include_directories (cookjson INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries (cookjson INTERFACE cookmem::cookmem)
target_compile_features (cookjson INTERFACE cxx_std_11)

# The test data is shared with the Java project.
set (COOKJSON_TEST_DATA "${CMAKE_CURRENT_SOURCE_DIR}/../cookjson/tests/data"
	CACHE PATH "The tests/data directory of the cookjson repository.")

if (COOKJSON_BUILD_TESTS)
	enable_testing ()

	add_executable (test_parser tests/test_parser.cpp)
	target_link_libraries (test_parser PRIVATE cookjson::cookjson)
	add_test (NAME test_parser
		COMMAND test_parser "${COOKJSON_TEST_DATA}")

	add_executable (example_parser examples/example_parser.cpp)
	target_link_libraries (example_parser PRIVATE cookjson::cookjson)
	add_test (NAME example_parser COMMAND example_parser)
endif ()
