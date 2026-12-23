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
