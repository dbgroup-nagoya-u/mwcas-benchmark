cmake_minimum_required(VERSION "3.28")

# decline in-source build
if("${CMAKE_SOURCE_DIR}" STREQUAL "${CMAKE_BINARY_DIR}")
  message(FATAL_ERROR "In-source builds are not allowed.")
endif()

# project information
project(
  mwcas_bench
  VERSION "0.1.0"
  DESCRIPTION "A benchmark program for comparing MwCAS implementations."
  LANGUAGES "CXX"
)

# enable features
include(FetchContent)

#------------------------------------------------------------------------------#
# Build options for benchmark
#------------------------------------------------------------------------------#

set(
  MWCAS_BENCH_MAX_TARGET_NUM
  "8" CACHE STRING
  "The maximum number of target words of MwCAS."
)

option(
  MWCAS_BENCH_USE_PMWCAS
  "Use microsoft/pmwcas as a competitor."
  OFF
)

set(
  MWCAS_BENCH_OVERRIDE_MIMALLOC
  "AUTO" CACHE STRING
  "Override entire memory allocation with mimalloc (AUTO: only in release builds)."
)
set_property(CACHE MWCAS_BENCH_OVERRIDE_MIMALLOC PROPERTY STRINGS "AUTO" "ON" "OFF")

# resolve AUTO in every configuration to follow changes of build types
string(TOUPPER "${MWCAS_BENCH_OVERRIDE_MIMALLOC}" MWCAS_BENCH_OVERRIDE_MIMALLOC_UPPER)
if(MWCAS_BENCH_OVERRIDE_MIMALLOC_UPPER STREQUAL "AUTO")
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(MWCAS_BENCH_USE_MIMALLOC ON)
  else()
    set(MWCAS_BENCH_USE_MIMALLOC OFF)
  endif()
elseif(MWCAS_BENCH_OVERRIDE_MIMALLOC)
  set(MWCAS_BENCH_USE_MIMALLOC ON)
else()
  set(MWCAS_BENCH_USE_MIMALLOC OFF)
endif()

#------------------------------------------------------------------------------#
# Utilities for external libraries
#------------------------------------------------------------------------------#

# define function to suppress compiler warnings caused by fetched libraries
function(SUPPRESS_EXTERNAL_WARNINGS EXTERNAL_DIR)
  get_property(EXTERNAL_TARGETS DIRECTORY "${EXTERNAL_DIR}" PROPERTY BUILDSYSTEM_TARGETS)
  foreach(EXTERNAL_TARGET IN LISTS EXTERNAL_TARGETS)
    # ignore warnings in headers included by our targets
    set_target_properties(${EXTERNAL_TARGET} PROPERTIES SYSTEM ON)

    # ignore warnings in sources
    get_target_property(EXTERNAL_TYPE ${EXTERNAL_TARGET} TYPE)
    if(NOT EXTERNAL_TYPE MATCHES "^(INTERFACE_LIBRARY|UTILITY)$")
      target_compile_options(${EXTERNAL_TARGET} PRIVATE -w)
    endif()
  endforeach()

  # apply to subdirectories recursively
  get_property(EXTERNAL_SUBDIRS DIRECTORY "${EXTERNAL_DIR}" PROPERTY SUBDIRECTORIES)
  foreach(EXTERNAL_SUBDIR IN LISTS EXTERNAL_SUBDIRS)
    SUPPRESS_EXTERNAL_WARNINGS("${EXTERNAL_SUBDIR}")
  endforeach()
endfunction()

#------------------------------------------------------------------------------#
# Configurations
#------------------------------------------------------------------------------#

# use our utility
FetchContent_Declare(
  cpp-utility
  GIT_REPOSITORY "https://github.com/dbgroup-nagoya-u/cpp-utility"
  GIT_TAG "daf40ee820032ab2ee459e6f73a09767e737712e" # v0.24.0
)
FetchContent_MakeAvailable(cpp-utility)

# use our benchmark utility with its command line options defined by Abseil Flags
set(CPP_BENCH_BUILD_ABSL_FLAGS ON)
FetchContent_Declare(
  cpp-benchmark
  GIT_REPOSITORY "https://github.com/dbgroup-nagoya-u/cpp-benchmark"
  GIT_TAG "e852fc6583875d16270b59d8c5bbf4b4140ecffd" # develop after v2.12.0
)
FetchContent_MakeAvailable(cpp-benchmark)

# use our MwCAS implementations
set(MWCAS_CAPACITY "${MWCAS_BENCH_MAX_TARGET_NUM}" CACHE STRING "" FORCE)
set(MWCAS_USE_BACKOFF ON CACHE BOOL "" FORCE) # compared with mwcas_no_backoff
FetchContent_Declare(
  mwcas
  GIT_REPOSITORY "https://github.com/dbgroup-nagoya-u/mwcas"
  GIT_TAG "c5df39e6488238633c5ded35947be4d53d261af7" # develop (v2.2.0)
)
FetchContent_MakeAvailable(mwcas)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/mwcas_no_backoff.cmake")

# use microsoft/pmwcas if required
if(${MWCAS_BENCH_USE_PMWCAS})
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/microsoft_pmwcas.cmake")
endif()

# use mimalloc as efficient memory allocator (installed one if any)
if(${MWCAS_BENCH_USE_MIMALLOC})
  message(STATUS "[${PROJECT_NAME}] override malloc/free using mimalloc.")
  find_package(mimalloc CONFIG QUIET)
  if(mimalloc_FOUND)
    message(STATUS "[${PROJECT_NAME}] mimalloc found: ver. ${mimalloc_VERSION}")
  else()
    message(STATUS "[${PROJECT_NAME}] mimalloc not found: fetching from GitHub")
    set(MI_BUILD_SHARED OFF CACHE BOOL "Disable mimalloc's shared library." FORCE)
    set(MI_BUILD_OBJECT OFF CACHE BOOL "Disable mimalloc's object library." FORCE)
    set(MI_BUILD_TESTS OFF CACHE BOOL "Disable mimalloc's unit tests." FORCE)
    FetchContent_Declare(
      mimalloc
      GIT_REPOSITORY "https://github.com/microsoft/mimalloc"
      GIT_TAG "1c842769cd1ef35f044f659804806505b58f0b48" # v3.7.1
    )
    set(CMAKE_MESSAGE_LOG_LEVEL "NOTICE") # hide status messages of mimalloc
    FetchContent_MakeAvailable(mimalloc)
    unset(CMAKE_MESSAGE_LOG_LEVEL)
    SUPPRESS_EXTERNAL_WARNINGS("${mimalloc_SOURCE_DIR}")
  endif()
endif()

#------------------------------------------------------------------------------#
# Build benchmark library
#------------------------------------------------------------------------------#

# define as library
add_library(${PROJECT_NAME} STATIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src/operation_engine.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/target.cpp"
)
add_library(dbgroup::${PROJECT_NAME} ALIAS ${PROJECT_NAME})
target_compile_features(${PROJECT_NAME} PUBLIC
  "cxx_std_20"
)
target_compile_options(${PROJECT_NAME} PRIVATE
  $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","Release">:-march=native>
  $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","RelWithDebInfo">:-fno-omit-frame-pointer>
  $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","Debug">:-g3>
  -Wall
  -Wextra
)
target_compile_definitions(${PROJECT_NAME} PUBLIC
  $<$<BOOL:${MWCAS_BENCH_USE_PMWCAS}>:MWCAS_BENCH_USE_PMWCAS>
)
target_include_directories(${PROJECT_NAME} PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(${PROJECT_NAME} PUBLIC
  dbgroup::cpp_utility
  dbgroup::cpp_bench
  dbgroup::mwcas
  dbgroup::mwcas_no_backoff
  $<$<BOOL:${MWCAS_BENCH_USE_PMWCAS}>:microsoft::pmwcas>
)
target_link_libraries(${PROJECT_NAME} PRIVATE
  $<$<BOOL:${MWCAS_BENCH_USE_MIMALLOC}>:mimalloc-static>
)

#------------------------------------------------------------------------------#
# Build each benchmark
#------------------------------------------------------------------------------#

# define function to add benchmarks in the same format
function(ADD_BENCHMARK BENCHMARK_TARGET)
  add_executable(${BENCHMARK_TARGET}
    "${CMAKE_CURRENT_SOURCE_DIR}/src/${BENCHMARK_TARGET}.cpp"
  )
  target_compile_features(${BENCHMARK_TARGET} PRIVATE
    "cxx_std_20"
  )
  target_compile_options(${BENCHMARK_TARGET} PRIVATE
    $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","Release">:-march=native>
    $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","RelWithDebInfo">:-fno-omit-frame-pointer>
    $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","Debug">:-g3>
    -Wall
    -Wextra
  )
  target_link_libraries(${BENCHMARK_TARGET} PRIVATE
    dbgroup::${PROJECT_NAME}
  )
endfunction()

# add executables
ADD_BENCHMARK("run_bench")
target_link_libraries(run_bench PRIVATE
  dbgroup::cpp_bench_absl
)

#------------------------------------------------------------------------------#
# Build unit tests
#------------------------------------------------------------------------------#

option(MWCAS_BENCH_BUILD_TESTS "Build unit tests" OFF)
if(${MWCAS_BENCH_BUILD_TESTS})
  enable_testing()
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/test")
endif()
