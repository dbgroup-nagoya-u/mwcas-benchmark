#------------------------------------------------------------------------------#
# Build our MwCAS implementations without back-off
#------------------------------------------------------------------------------#
# Back-off before helping other MwCAS operations is switched at compile time by
# `MWCAS_USE_BACKOFF`. To measure the implementations with and without it in a
# single binary, the sources of the mwcas library are copied with the namespace
# `::dbgroup::atomic::mwcas` renamed into `::dbgroup::atomic::mwcas_no_backoff`
# (also include paths and guards) and with `kUseBackOff` fixed to false. The
# copies are linked as `dbgroup::mwcas_no_backoff`.

set(MWCAS_NO_BACKOFF_DIR "${CMAKE_CURRENT_BINARY_DIR}/mwcas_no_backoff")

file(GLOB_RECURSE MWCAS_NO_BACKOFF_HEADERS
  RELATIVE "${mwcas_SOURCE_DIR}"
  "${mwcas_SOURCE_DIR}/include/dbgroup/atomic/mwcas/*.hpp"
)
# only the implementations compared with and without back-off
set(MWCAS_NO_BACKOFF_SOURCES
  "src/lock_free/aopt_descriptor.cpp"
  "src/lock_free/casn_descriptor.cpp"
  "src/lock_free/mwcas_descriptor.cpp"
)

set(MWCAS_BACKOFF_FLAG "kUseBackOff = (MWCAS_USE_BACKOFF);")
set(MWCAS_BACKOFF_FLAG_FOUND OFF)
foreach(MWCAS_FILE IN LISTS MWCAS_NO_BACKOFF_HEADERS MWCAS_NO_BACKOFF_SOURCES)
  file(READ "${mwcas_SOURCE_DIR}/${MWCAS_FILE}" CONTENT)
  string(FIND "${CONTENT}" "${MWCAS_BACKOFF_FLAG}" MWCAS_FLAG_POS)
  if(NOT MWCAS_FLAG_POS EQUAL -1)
    set(MWCAS_BACKOFF_FLAG_FOUND ON)
  endif()
  string(REPLACE "${MWCAS_BACKOFF_FLAG}" "kUseBackOff = false;" CONTENT "${CONTENT}")
  string(REPLACE "dbgroup/atomic/mwcas/" "dbgroup/atomic/mwcas_no_backoff/" CONTENT "${CONTENT}")
  string(REPLACE "dbgroup::atomic::mwcas" "dbgroup::atomic::mwcas_no_backoff" CONTENT "${CONTENT}")
  string(REPLACE "DBGROUP_ATOMIC_MWCAS_" "DBGROUP_ATOMIC_MWCAS_NO_BACKOFF_" CONTENT "${CONTENT}")

  # `configure_file` does not touch the output if its content is not changed
  string(REPLACE
    "dbgroup/atomic/mwcas/" "dbgroup/atomic/mwcas_no_backoff/" MWCAS_OUT_FILE "${MWCAS_FILE}"
  )
  file(WRITE "${MWCAS_NO_BACKOFF_DIR}/copy.tmp" "${CONTENT}")
  configure_file(
    "${MWCAS_NO_BACKOFF_DIR}/copy.tmp"
    "${MWCAS_NO_BACKOFF_DIR}/${MWCAS_OUT_FILE}"
    COPYONLY
  )
endforeach()
if(NOT MWCAS_BACKOFF_FLAG_FOUND)
  message(FATAL_ERROR "[mwcas_no_backoff] The flag for back-off is not found in the mwcas library.")
endif()

list(TRANSFORM MWCAS_NO_BACKOFF_SOURCES PREPEND "${MWCAS_NO_BACKOFF_DIR}/")
add_library(mwcas_no_backoff STATIC ${MWCAS_NO_BACKOFF_SOURCES})
add_library(dbgroup::mwcas_no_backoff ALIAS mwcas_no_backoff)
target_compile_features(mwcas_no_backoff PUBLIC
  "cxx_std_20"
)
# use the same options as the original library (including those of sanitizers)
target_compile_options(mwcas_no_backoff PRIVATE
  $<TARGET_PROPERTY:mwcas,COMPILE_OPTIONS>
)
target_include_directories(mwcas_no_backoff PUBLIC
  "${MWCAS_NO_BACKOFF_DIR}/include"
)
# reuse the compile definitions and dependencies of the original library
target_link_libraries(mwcas_no_backoff PUBLIC
  dbgroup::mwcas
)
