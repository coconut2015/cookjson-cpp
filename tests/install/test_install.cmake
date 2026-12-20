# Install cookjson-cpp to a directory in BUILD_DIR, then build and run the project
# in this directory with it.
set (prefix "${BUILD_DIR}/install_test/prefix")
set (build "${BUILD_DIR}/install_test/build")
file (REMOVE_RECURSE "${BUILD_DIR}/install_test")

function (run)
	execute_process (COMMAND ${ARGV} RESULT_VARIABLE result)
	if (NOT result EQUAL 0)
		message (FATAL_ERROR "failed: ${ARGV}")
	endif ()
endfunction ()

if (NOT CONFIG)
	set (CONFIG Release)
endif ()
set (options -G "${GENERATOR}")
if (PLATFORM)
	list (APPEND options -A "${PLATFORM}")
endif ()
if (NOT GENERATOR MATCHES "Visual Studio|Xcode")
	list (APPEND options "-DCMAKE_CXX_COMPILER=${COMPILER}")
endif ()

# cmake --install needs CMake 3.15
run ("${CMAKE_COMMAND}" "-DCMAKE_INSTALL_PREFIX=${prefix}" "-DCMAKE_INSTALL_CONFIG_NAME=${CONFIG}"
	-P "${BUILD_DIR}/cmake_install.cmake")
run ("${CMAKE_COMMAND}" ${options} "-DCMAKE_PREFIX_PATH=${prefix}" "-DVERSION=${VERSION}"
	"-DCMAKE_BUILD_TYPE=${CONFIG}" -S "${CMAKE_CURRENT_LIST_DIR}" -B "${build}")
run ("${CMAKE_COMMAND}" --build "${build}" --config "${CONFIG}")
execute_process (COMMAND "${CMAKE_CTEST_COMMAND}" -C "${CONFIG}" --output-on-failure
	WORKING_DIRECTORY "${build}" RESULT_VARIABLE result)
if (NOT result EQUAL 0)
	message (FATAL_ERROR "the installed headers do not work")
endif ()
