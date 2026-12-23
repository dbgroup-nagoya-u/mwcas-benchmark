#------------------------------------------------------------------------------#
# Configure sanitizers
#------------------------------------------------------------------------------#

set(
  MWCAS_BENCH_TEST_SANITIZER
  "none" CACHE STRING
  "Sanitizers for unit tests and their dependencies (none, thread, or address)."
)
set_property(CACHE MWCAS_BENCH_TEST_SANITIZER PROPERTY STRINGS none thread address)

if(MWCAS_BENCH_TEST_SANITIZER STREQUAL "thread")
  set(DBGROUP_SANITIZER_FLAGS -fsanitize=thread)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(WARNING
      "[${PROJECT_NAME}] GCC's ThreadSanitizer may abort with \"unexpected memory mapping\" "
      "under address space layout randomization. Use Clang 18 or later, or run "
      "tests via \"setarch $(uname -m) -R\".")
  endif()
elseif(MWCAS_BENCH_TEST_SANITIZER STREQUAL "address")
  # make UBSan errors fail unit tests
  set(DBGROUP_SANITIZER_FLAGS
    -fsanitize=address,undefined
    -fno-sanitize-recover=undefined
    -fno-omit-frame-pointer
  )
elseif(NOT MWCAS_BENCH_TEST_SANITIZER STREQUAL "none")
  message(FATAL_ERROR
    "[${PROJECT_NAME}] MWCAS_BENCH_TEST_SANITIZER must be none, thread, or address.")
endif()

if(DBGROUP_SANITIZER_FLAGS)
  if(MWCAS_BENCH_USE_MIMALLOC)
    message(FATAL_ERROR
      "[${PROJECT_NAME}] Sanitizers cannot be used with MWCAS_BENCH_OVERRIDE_MIMALLOC.")
  endif()

  # instrument unit tests and GoogleTest fetched below
  add_compile_options(${DBGROUP_SANITIZER_FLAGS})

  # instrument our libraries and benchmark built in the parent directory
  foreach(DBGROUP_DEP_TARGET cpp_utility memory_manager mwcas cpp_bench_absl ${PROJECT_NAME} run_bench)
    if(TARGET ${DBGROUP_DEP_TARGET})
      target_compile_options(${DBGROUP_DEP_TARGET} PRIVATE ${DBGROUP_SANITIZER_FLAGS})
    endif()
  endforeach()

  # link sanitizer runtimes with unit tests and the benchmark
  target_link_options(${PROJECT_NAME} PUBLIC ${DBGROUP_SANITIZER_FLAGS})
endif()

#------------------------------------------------------------------------------#
# Configure GoogleTest
#------------------------------------------------------------------------------#

find_package(GTest CONFIG QUIET)
if(GTest_FOUND)
  message(STATUS "[${PROJECT_NAME}] GTest found: ver. ${GTest_VERSION}")
else()
  message(STATUS "[${PROJECT_NAME}] GTest not found: fetching from GitHub")
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY "https://github.com/google/googletest"
    GIT_TAG "063de7e9578f82b369302001269680b4b1553359" # v1.18.0
  )
  set(CMAKE_MESSAGE_LOG_LEVEL "NOTICE") # hide status messages of GoogleTest
  FetchContent_MakeAvailable(googletest)
  unset(CMAKE_MESSAGE_LOG_LEVEL)
  SUPPRESS_EXTERNAL_WARNINGS("${googletest_SOURCE_DIR}")
endif()

#------------------------------------------------------------------------------#
# Build unit tests
#------------------------------------------------------------------------------#

# define function to add unit tests in the same format
function(ADD_MWCAS_BENCH_TEST MWCAS_BENCH_TEST_TARGET)
  add_executable(${MWCAS_BENCH_TEST_TARGET}
    "${CMAKE_CURRENT_SOURCE_DIR}/${MWCAS_BENCH_TEST_TARGET}.cpp"
  )
  target_compile_features(${MWCAS_BENCH_TEST_TARGET} PRIVATE
    "cxx_std_20"
  )
  target_compile_options(${MWCAS_BENCH_TEST_TARGET} PRIVATE
    $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","Release">:-march=native>
    $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","RelWithDebInfo">:-fno-omit-frame-pointer>
    $<$<STREQUAL:"${CMAKE_BUILD_TYPE}","Debug">:-g3>
    -Wall
    -Wextra
  )
  target_link_libraries(${MWCAS_BENCH_TEST_TARGET} PRIVATE
    dbgroup::${PROJECT_NAME}
    GTest::gtest_main
  )
  add_test(NAME ${MWCAS_BENCH_TEST_TARGET} COMMAND $<TARGET_FILE:${MWCAS_BENCH_TEST_TARGET}>)
endfunction()

# add unit tests to build targets
ADD_MWCAS_BENCH_TEST("operation_engine_test")
ADD_MWCAS_BENCH_TEST("target_test")
