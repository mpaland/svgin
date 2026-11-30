cmake_minimum_required(VERSION 3.15)   # 3.15: MSVC warning flags are not preset

project(svg VERSION 0.1.0 LANGUAGES CXX)   # x-release-please-version

# build the tests by default only if this is the top level project
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(SVG_IS_TOP_LEVEL ON)
else()
  set(SVG_IS_TOP_LEVEL OFF)
endif()

option(SVG_BUILD_TESTS                   "Build the svg test suite"                ${SVG_IS_TOP_LEVEL})
option(SVG_BUILD_FUZZER                  "Build the svg fuzzer (clang, libFuzzer)" OFF)
option(SVG_DISABLE_SUPPORT_GRADIENT      "Disable support for gradients"           OFF)
option(SVG_DISABLE_SUPPORT_STROKE        "Disable support for strokes"             OFF)
option(SVG_DISABLE_SUPPORT_DASH          "Disable support for dashed strokes"      OFF)
option(SVG_DISABLE_SUPPORT_ARC           "Disable support for elliptical arcs"     OFF)
option(SVG_DISABLE_SUPPORT_ANTIALIASING  "Disable support for antialiasing"        OFF)
option(SVG_DISABLE_SUPPORT_STYLE_ATTR    "Disable support for the style attribute" OFF)
option(SVG_DISABLE_SUPPORT_COLOR_NAMES   "Disable support for color names"         OFF)
option(SVG_DISABLE_SUPPORT_USE           "Disable support for the use element"     OFF)

# collect the compiler switches selected above
set(SVG_DEFINES "")
foreach(feature GRADIENT STROKE DASH ARC ANTIALIASING STYLE_ATTR COLOR_NAMES USE)
  if(SVG_DISABLE_SUPPORT_${feature})
    list(APPEND SVG_DEFINES SVG_DISABLE_SUPPORT_${feature})
  endif()
endforeach()


# the header only library (svg.h)
add_library(svg INTERFACE)
add_library(svg::svg ALIAS svg)
target_include_directories(svg INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(svg INTERFACE cxx_std_11)


# the tests
if(SVG_BUILD_TESTS)
  enable_testing()

  if(MSVC)
    set(SVG_WARNINGS /W4 /permissive-)
  else()
    set(SVG_WARNINGS -Wall -Wextra -pedantic -Wshadow -Wconversion -Wsign-conversion)
  endif()

  # C++11 with the warnings and the compiler switches above for all test programs,
  # the vendored headers in test/ (Catch, stb) are included as system headers without warnings
  function(svg_test_target target)
    target_link_libraries(${target} PRIVATE svg::svg)
    target_include_directories(${target} SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/test)
    target_compile_definitions(${target} PRIVATE ${SVG_DEFINES})
    target_compile_options(${target} PRIVATE ${SVG_WARNINGS})
    if(MSVC)
      # the test helpers use the standard file functions
      target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    set_target_properties(${target} PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  endfunction()

  # the test sources, one file per topic
  set(SVG_TEST_SOURCES
    test/test_api.cpp
    test/test_common.cpp
    test/test_fixed.cpp
    test/test_number.cpp
    test/test_paint.cpp
    test/test_path.cpp
    test/test_raster.cpp
    test/test_robustness.cpp
    test/test_shapes.cpp
    test/test_stroke.cpp
    test/test_structure.cpp
    test/test_transform.cpp
    test/test_w3c.cpp
    test/test_xml.cpp
  )

  # the Catch main() is compiled only once and without our warning flags
  add_library(svg_catch STATIC test/test_main.cpp)
  target_include_directories(svg_catch SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/test)
  set_target_properties(svg_catch PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
                                             COMPILE_WARNING_AS_ERROR OFF)

  # the test suite (Catch v2, single header)
  add_executable(svg_tests ${SVG_TEST_SOURCES})
  target_link_libraries(svg_tests PRIVATE svg_catch)
  svg_test_target(svg_tests)
  # the W3C test suite is fetched by tools/w3c_fetch.py
  set(SVG_W3C_DIR "${CMAKE_CURRENT_SOURCE_DIR}/test/w3c/suite" CACHE PATH "Directory of the W3C SVG Tiny 1.2 test suite")
  target_compile_definitions(svg_tests PRIVATE SVG_W3C_DIR="${SVG_W3C_DIR}" SVG_W3C_MANIFEST="${CMAKE_CURRENT_SOURCE_DIR}/test/w3c/manifest.txt")
  add_test(NAME svg_tests COMMAND svg_tests "~[w3c]")
  add_test(NAME svg_w3c   COMMAND svg_tests "[w3c]")

  # The renderer as it is used on an embedded system: without exceptions and RTTI and, if the compiler has the
  # option, without the floating point registers, so any use of float or double is a compiler error.
  # The object file must not refer to the heap or to any other library function
  add_library(svg_freestanding OBJECT test/freestanding.cpp)
  svg_test_target(svg_freestanding)
  if(NOT MSVC)
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag(-mgeneral-regs-only SVG_HAS_GENERAL_REGS_ONLY)
    target_compile_options(svg_freestanding PRIVATE -fno-exceptions -fno-rtti $<$<BOOL:${SVG_HAS_GENERAL_REGS_ONLY}>:-mgeneral-regs-only>)
    if(CMAKE_NM AND NOT CMAKE_CXX_FLAGS MATCHES "sanitize|coverage")
      add_test(NAME svg_symbols COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DOBJECT=$<TARGET_OBJECTS:svg_freestanding>
                                        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_symbols.cmake)
    endif()
  endif()
endif()


# the fuzzer: svg_fuzz -max_total_time=60 <corpus directory> test/w3c/suite/svggen
if(SVG_BUILD_FUZZER)
  add_executable(svg_fuzz test/fuzz/fuzz_render.cpp)
  target_link_libraries(svg_fuzz PRIVATE svg::svg)
  target_compile_options(svg_fuzz PRIVATE -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all)
  target_link_options(svg_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
  set_target_properties(svg_fuzz PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
endif()
