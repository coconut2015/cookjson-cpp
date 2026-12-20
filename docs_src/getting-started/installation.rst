Installation
============

How to add cookjson-cpp to a project, with CMake or without. It is only headers, so there is
nothing to build.

Requirements
------------

- A C++11 compiler. GCC, Clang and Apple Clang are tested with C++11, and MSVC
  with C++14, the oldest that it has.
- CMake 3.14 or later, if you use the CMake target.

With CMake
----------

CMake can download cookjson-cpp:

.. code-block:: cmake

   include (FetchContent)
   FetchContent_Declare (cookjson-cpp
       GIT_REPOSITORY https://github.com/coconut2015/cookjson-cpp.git
       GIT_TAG        v1.0.0)
   FetchContent_MakeAvailable (cookjson-cpp)

   target_link_libraries (your_program PRIVATE cookjson::cookjson)

If you have a copy of the repository in your project, use this instead:

.. code-block:: cmake

   add_subdirectory (cookjson-cpp)
   target_link_libraries (your_program PRIVATE cookjson::cookjson)

The target adds the include directory and asks for C++11. The tests are not built
as part of another project.

You can also install it, to share it between projects. ``cmake --install`` needs CMake 3.15:

.. code-block:: bash

   cmake -S cookjson-cpp -B build -DCOOKJSON_BUILD_TESTS=OFF
   cmake --install build --prefix /usr/local

A project then finds it with:

.. code-block:: cmake

   find_package (cookjson 1.0 REQUIRED)
   target_link_libraries (your_program PRIVATE cookjson::cookjson)

Without CMake
-------------

Add the ``include`` directory to the include path of your compiler:

.. code-block:: bash

   c++ -std=c++11 -O2 -Icookjson-cpp/include program.cpp

Including it
------------

One header has everything, in the namespace ``cookjson``:

.. code-block:: cpp

   #include <cookjson.h>

``COOKJSON_VERSION`` is the version as one number, such as ``10000`` for 1.0.0:

.. code-block:: cpp

   #if COOKJSON_VERSION >= 10000

Versions with the same first number are compatible: a program that works with 1.0 also works
with later versions up to 2.0. In the :doc:`reference <../reference/version>`, *Since* is the version that
added a function.

Next steps
----------

Continue with the :doc:`quick-start`.
