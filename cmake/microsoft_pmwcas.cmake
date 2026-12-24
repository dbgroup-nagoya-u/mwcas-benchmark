if(NOT TARGET microsoft::pmwcas)
  # configure libraries
  find_package(Threads)

  # prepare source files
  FetchContent_Declare(
    microsoft_pmwcas
    GIT_REPOSITORY "https://github.com/microsoft/pmwcas.git"
    GIT_TAG "3c50dec9cfbe31e3c4b02ef7e0ffd9f0a210adc3" # latest at Feb. 23, 2024
    SOURCE_SUBDIR "include" # only fetch sources because this has no CMakeLists.txt
  )
  FetchContent_MakeAvailable(microsoft_pmwcas)
  set(MICROSOFT_PMWCAS_SOURCES
    ${microsoft_pmwcas_SOURCE_DIR}/src/common/allocator_internal.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/common/pmwcas_internal.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/common/environment_internal.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/common/epoch.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/environment/environment.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/environment/environment_linux.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/mwcas/mwcas.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/util/nvram.cc
    ${microsoft_pmwcas_SOURCE_DIR}/src/util/status.cc
  )

  # fix target addresses to be flushed
  set(MICROSOFT_PMWCAS_MWCAS_H "${microsoft_pmwcas_SOURCE_DIR}/src/mwcas/mwcas.h")
  execute_process(
    COMMAND bash "-c" "sed -i '172 s/&address_/address_/' ${MICROSOFT_PMWCAS_MWCAS_H}"
  )

  # build library
  add_library(microsoft_pmwcas STATIC ${MICROSOFT_PMWCAS_SOURCES})
  add_library(microsoft::pmwcas ALIAS microsoft_pmwcas)
  target_compile_features(microsoft_pmwcas PUBLIC
    "cxx_std_11"
  )
  target_compile_options(microsoft_pmwcas PRIVATE
    -w # ignore warnings in sources
  )
  target_include_directories(microsoft_pmwcas SYSTEM PUBLIC
    "${microsoft_pmwcas_SOURCE_DIR}/"
    "${microsoft_pmwcas_SOURCE_DIR}/src"
    "${microsoft_pmwcas_SOURCE_DIR}/include"
  )
  target_compile_definitions(microsoft_pmwcas PUBLIC
    DESC_CAP=${MWCAS_BENCH_MAX_TARGET_NUM}
  )
  target_link_libraries(microsoft_pmwcas PUBLIC
    Threads::Threads
    rt
    numa
  )
endif()
