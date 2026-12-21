cmake_minimum_required (VERSION 3.14)

# The version is in include/cookjson/version.h.  CMake runs again if it changes.
set (COOKJSON_VERSION_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/include/cookjson/version.h")
file (READ "${COOKJSON_VERSION_HEADER}" COOKJSON_VERSION_TEXT)
foreach (part MAJOR MINOR PATCH)
	if (NOT COOKJSON_VERSION_TEXT MATCHES "#define COOKJSON_VERSION_${part} ([0-9]+)")
		message (FATAL_ERROR "COOKJSON_VERSION_${part} is not in ${COOKJSON_VERSION_HEADER}")
	endif ()
	set (COOKJSON_VERSION_${part} "${CMAKE_MATCH_1}")
endforeach ()
set_property (DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${COOKJSON_VERSION_HEADER}")

project (CookJson
	VERSION ${COOKJSON_VERSION_MAJOR}.${COOKJSON_VERSION_MINOR}.${COOKJSON_VERSION_PATCH}
	LANGUAGES CXX)

include (GNUInstallDirs)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	set (COOKJSON_IS_TOP_LEVEL ON)
else ()
	set (COOKJSON_IS_TOP_LEVEL OFF)
endif ()

option (COOKJSON_BUILD_TESTS
	"Build the cookjson-cpp tests and examples."
	${COOKJSON_IS_TOP_LEVEL})

option (COOKJSON_INSTALL
	"Install the headers, and the files for find_package (cookjson)."
	${COOKJSON_IS_TOP_LEVEL})

option (COOKJSON_BUILD_BENCHMARKS
	"Build the benchmarks, which need RapidJSON and CMake 3.18."
	OFF)

# cookjson-cpp is header-only.
add_library (cookjson INTERFACE)
add_library (cookjson::cookjson ALIAS cookjson)
target_include_directories (cookjson INTERFACE
	"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
	"$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_compile_features (cookjson INTERFACE cxx_std_11)

if (COOKJSON_INSTALL)
	include (CMakePackageConfigHelpers)
	set (COOKJSON_INSTALL_CMAKEDIR "${CMAKE_INSTALL_DATADIR}/cookjson/cmake")

	install (DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
	install (TARGETS cookjson EXPORT cookjsonTargets)
	install (EXPORT cookjsonTargets
		NAMESPACE cookjson::
		DESTINATION "${COOKJSON_INSTALL_CMAKEDIR}")

	configure_package_config_file (
		cmake/cookjsonConfig.cmake.in
		"${CMAKE_CURRENT_BINARY_DIR}/cookjsonConfig.cmake"
		INSTALL_DESTINATION "${COOKJSON_INSTALL_CMAKEDIR}")
	# Headers do not depend on the architecture.
	write_basic_package_version_file (
		"${CMAKE_CURRENT_BINARY_DIR}/cookjsonConfigVersion.cmake"
		COMPATIBILITY SameMajorVersion
		ARCH_INDEPENDENT)
	install (FILES
		"${CMAKE_CURRENT_BINARY_DIR}/cookjsonConfig.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/cookjsonConfigVersion.cmake"
		DESTINATION "${COOKJSON_INSTALL_CMAKEDIR}")
endif ()

# The test data is in the cookjson repository.
set (COOKJSON_TEST_DATA "${CMAKE_CURRENT_SOURCE_DIR}/../cookjson/tests/data"
	CACHE PATH "The tests/data directory of the cookjson repository.")

# An example of the documentation uses cookmem.  The library does not need it.
set (COOKMEM_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../cookmem/include"
	CACHE PATH "The include directory of the cookmem repository.")

if (COOKJSON_BUILD_TESTS)
	enable_testing ()

	add_executable (test_reader tests/test_reader.cpp)
	target_link_libraries (test_reader PRIVATE cookjson::cookjson)
	add_test (NAME test_reader
		COMMAND test_reader "${COOKJSON_TEST_DATA}")

	# Random inputs, which the parts of the library have to agree on
	add_executable (fuzz tests/fuzz.cpp)
	target_link_libraries (fuzz PRIVATE cookjson::cookjson)
	add_test (NAME fuzz
		COMMAND fuzz 20000 "${COOKJSON_TEST_DATA}")

	add_executable (test_transcode tests/test_transcode.cpp)
	target_link_libraries (test_transcode PRIVATE cookjson::cookjson)
	add_test (NAME test_transcode COMMAND test_transcode)

	add_executable (test_utilities tests/test_utilities.cpp)
	target_link_libraries (test_utilities PRIVATE cookjson::cookjson)
	add_test (NAME test_utilities COMMAND test_utilities)

	add_executable (test_value tests/test_value.cpp)
	target_link_libraries (test_value PRIVATE cookjson::cookjson)
	add_test (NAME test_value
		COMMAND test_value "${COOKJSON_TEST_DATA}")

	add_executable (test_writer tests/test_writer.cpp)
	target_link_libraries (test_writer PRIVATE cookjson::cookjson)
	add_test (NAME test_writer
		COMMAND test_writer "${COOKJSON_TEST_DATA}")

	add_executable (example_reader examples/example_reader.cpp)
	target_link_libraries (example_reader PRIVATE cookjson::cookjson)
	add_test (NAME example_reader COMMAND example_reader)

	add_executable (example_dom examples/example_dom.cpp)
	target_link_libraries (example_dom PRIVATE cookjson::cookjson)
	add_test (NAME example_dom COMMAND example_dom)

	# Install to the build directory, and use that from another project.
	if (COOKJSON_INSTALL)
		add_test (NAME install
			COMMAND "${CMAKE_COMMAND}"
				"-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
				"-DVERSION=${PROJECT_VERSION}"
				"-DCONFIG=$<CONFIG>"
				"-DGENERATOR=${CMAKE_GENERATOR}"
				"-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
				"-DCOMPILER=${CMAKE_CXX_COMPILER}"
				-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/install/test_install.cmake")
	endif ()

	# The examples of the documentation, with the output that it shows.
	set (COOKJSON_DOCS_EXAMPLES dom encodings errors events nested numbers source utf16 writing)
	if (EXISTS "${COOKMEM_INCLUDE_DIR}/cookmem.h")
		list (APPEND COOKJSON_DOCS_EXAMPLES allocator)
	else ()
		message (STATUS "docs_allocator is not built, since there is no cookmem in ${COOKMEM_INCLUDE_DIR}")
	endif ()
	foreach (name ${COOKJSON_DOCS_EXAMPLES})
		add_executable (docs_${name} tests/docs/${name}.cpp)
		target_link_libraries (docs_${name} PRIVATE cookjson::cookjson)
		add_test (NAME docs_${name}
			COMMAND "${CMAKE_COMMAND}"
				"-DPROGRAM=$<TARGET_FILE:docs_${name}>"
				"-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/docs/${name}.txt"
				-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/docs/compare_output.cmake")
	endforeach ()
	if (TARGET docs_allocator)
		target_include_directories (docs_allocator SYSTEM PRIVATE "${COOKMEM_INCLUDE_DIR}")
	endif ()
endif ()

if (COOKJSON_BUILD_BENCHMARKS)
	set (RAPIDJSON_INCLUDE_DIR "" CACHE PATH
		"The include directory of RapidJSON.  It is downloaded if this is empty.")
	if (RAPIDJSON_INCLUDE_DIR)
		set (COOKJSON_RAPIDJSON_INCLUDE "${RAPIDJSON_INCLUDE_DIR}")
	else ()
		# SOURCE_SUBDIR has no CMakeLists.txt, so this only downloads RapidJSON
		# without adding its targets.  The last release is from 2016.
		include (FetchContent)
		FetchContent_Declare (rapidjson
			GIT_REPOSITORY https://github.com/Tencent/rapidjson.git
			GIT_TAG        297637bc0a0f00dc504dbc1a47ebdaa577f8ae19
			GIT_SUBMODULES ""
			SOURCE_SUBDIR  include)
		FetchContent_MakeAvailable (rapidjson)
		set (COOKJSON_RAPIDJSON_INCLUDE "${rapidjson_SOURCE_DIR}/include")
	endif ()

	set (COOKJSON_BENCHMARKS benchmark_rapidjson)
	if (CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64|ARM64")
		list (APPEND COOKJSON_BENCHMARKS benchmark_rapidjson_simd)
		set (COOKJSON_RAPIDJSON_SIMD RAPIDJSON_NEON)
	elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64|i[3-6]86|X86")
		list (APPEND COOKJSON_BENCHMARKS benchmark_rapidjson_simd)
		set (COOKJSON_RAPIDJSON_SIMD RAPIDJSON_SSE42)
	else ()
		message (STATUS "RapidJSON has no SIMD for ${CMAKE_SYSTEM_PROCESSOR}")
	endif ()

	foreach (name ${COOKJSON_BENCHMARKS})
		add_executable (${name}
			benchmarks/build_dom.cpp
			benchmarks/count_memory.cpp
			benchmarks/find_tokens.cpp
			benchmarks/get_values.cpp
			benchmarks/inputs.cpp
			benchmarks/main.cpp
			benchmarks/measure.cpp
			benchmarks/read_files.cpp
			benchmarks/write_values.cpp)
		target_link_libraries (${name} PRIVATE cookjson::cookjson)
		target_include_directories (${name} SYSTEM PRIVATE "${COOKJSON_RAPIDJSON_INCLUDE}")
	endforeach ()
	if (TARGET benchmark_rapidjson_simd)
		target_compile_definitions (benchmark_rapidjson_simd PRIVATE ${COOKJSON_RAPIDJSON_SIMD})
		# also for Clang with the options of MSVC
		if (COOKJSON_RAPIDJSON_SIMD STREQUAL "RAPIDJSON_SSE42" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
			target_compile_options (benchmark_rapidjson_simd PRIVATE -msse4.2)
		endif ()
	endif ()
endif ()
