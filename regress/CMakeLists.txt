
include(GenerateCommandTable)

if (CMOCKA_FOUND)
  set(CMOCKA_TEST_PROGRAMS
    arithmetic
    buffer
    crypto_clear
    shell_completion
    shell_invocation
    shell_words
    source_seek_compute_offset
  )

  # When zip is built as a shared library, its directory is not on PATH when
  # tests run, so make sure the library (and zlib) can be found on Windows.
  set(path "$<TARGET_FILE_DIR:zip>;$ENV{PATH}")
  if (TARGET zlib)
    set(path "$<TARGET_FILE_DIR:zlib>;${path}")
  endif()
  if (NOT IS_WINDOWS)
    string(REPLACE ";" "\\;" path "${path}")
  endif()

  foreach(PROGRAM IN LISTS CMOCKA_TEST_PROGRAMS)
    add_executable(${PROGRAM} programs/${PROGRAM}.c programs/cmocka_utilities.c)
    if (PROGRAM STREQUAL "buffer")
      target_link_libraries(${PROGRAM} zip_regress ${CMOCKA_LIBRARIES})
    else()
      target_link_libraries(${PROGRAM} zip ${CMOCKA_LIBRARIES})
    endif()
    target_include_directories(${PROGRAM} PRIVATE BEFORE ${PROJECT_SOURCE_DIR}/lib ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR} ${CMOCKA_INCLUDE_DIRS}) 

    add_test(NAME ${PROGRAM} COMMAND ${PROGRAM})
    set_tests_properties(${PROGRAM} PROPERTIES ENVIRONMENT "PATH=${path}")
  endforeach()

  # The internal symbol is hidden when zip is a shared library, so link against the file directly.
  target_sources(crypto_clear PRIVATE ${PROJECT_SOURCE_DIR}/lib/zip_crypto.c)

  target_link_libraries(shell_completion shell)
  target_link_libraries(shell_invocation shell)
  target_link_libraries(shell_words shell)

  # Allocation failure cannot be injected through sourcesh; use a test-only linker wrapper.
  if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_executable(source_buffer_atomicity programs/source_buffer_atomicity.c programs/cmocka_utilities.c)
    target_link_libraries(source_buffer_atomicity zip_regress ${CMOCKA_LIBRARIES})
    target_include_directories(source_buffer_atomicity PRIVATE ${CMOCKA_INCLUDE_DIRS})
    target_link_options(source_buffer_atomicity PRIVATE -Wl,--wrap=malloc)
    add_test(NAME source_buffer_atomicity COMMAND source_buffer_atomicity)
  endif()
endif()

if (NIHTEST)
  set(TEST_PROGRAMS
    add_from_filep
    can_clone_file
    exact_read_integrity
    filep_error
    fopen_unchanged
    fread
    fseek
    source_seek
    tryopen
  )

  set(HOLE_USERS
    hole
    ziptool_regress
    ziptool_regress_nonrandom
  )

  set(REGRESS_SOURCES_SOURCES
    programs/regress_sources/source_hole.c
    programs/regress_sources/source_nul.c
  )

  set(ZIPSH_REGRESS_SOURCES
    programs/zipsh/add_data.c
    programs/zipsh/add_nul.c
    programs/zipsh/echo.c
    programs/zipsh/lookup.c
    programs/zipsh/replace_data.c
    programs/zipsh/zipsh_regress.c
    ${REGRESS_SOURCES_SOURCES}
  )

  set(ZIPSH_SOURCES_RELATIVE)
  foreach(source IN LISTS ZIPSH_SOURCES)
    list(APPEND ZIPSH_SOURCES_RELATIVE "../src/${source}")
  endforeach()


  add_executable(zipsh_regress zipsh_regress_commands.c ${ZIPSH_REGRESS_SOURCES})
  target_include_directories(zipsh_regress PUBLIC programs/zipsh_regress programs/regress_sources ${PROJECT_BINARY_DIR})
  target_link_libraries(zipsh_regress zipsh_common)
  if (ENABLE_COVERAGE)
    target_compile_options(zipsh_regress PRIVATE -coverage)
    target_link_options(zipsh_regress PRIVATE -coverage)
  endif()

  add_executable(zipsh_regress_nonrandom zipsh_regress_commands.c ${ZIPSH_REGRESS_SOURCES} ${ZIPSH_SOURCES_RELATIVE})
  target_include_directories(zipsh_regress_nonrandom PUBLIC programs/zipsh_regress programs/regress_sources ${PROJECT_BINARY_DIR} ${PROJECT_SOURCE_DIR}/src/shell ${PROJECT_SOURCE_DIR}/src/zipsh ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(zipsh_regress_nonrandom shell_util zip_regress)
  if (ENABLE_COVERAGE)
    target_compile_options(zipsh_regress_nonrandom PRIVATE -coverage)
    target_link_options(zipsh_regress_nonrandom PRIVATE -coverage)
  endif()

  set(SOURCESH_SOURCES
    programs/sourcesh/at_eof.c
    programs/sourcesh/begin_write.c
    programs/sourcesh/close.c
    programs/sourcesh/commit_write.c
    programs/sourcesh/create_buffer.c
    programs/sourcesh/create_file.c
    programs/sourcesh/create_hole.c
    programs/sourcesh/create_nul.c
    programs/sourcesh/create_window.c
    programs/sourcesh/create_zip_file.c
    programs/sourcesh/free.c
    programs/sourcesh/is_seekable.c
    programs/sourcesh/open.c
    programs/sourcesh/opened_sources.c
    programs/sourcesh/read.c
    programs/sourcesh/rollback_write.c
    programs/sourcesh/seek.c
    programs/sourcesh/seek_write.c
    programs/sourcesh/sourcesh.c
    programs/sourcesh/supports.c
    programs/sourcesh/stat.c
    programs/sourcesh/tell.c
    programs/sourcesh/tell_write.c
    programs/sourcesh/write.c
    programs/zipsh/echo.c
    ${REGRESS_SOURCES_SOURCES}
  )

  add_executable(sourcesh sourcesh_commands.c ${SOURCESH_SOURCES})
  target_include_directories(sourcesh PUBLIC programs/sourcesh programs/regress_sources ${PROJECT_BINARY_DIR})
  target_link_libraries(sourcesh shell_util zip_regress)
  if (ENABLE_COVERAGE)
    target_compile_options(sourcesh PRIVATE -coverage)
    target_link_options(sourcesh PRIVATE -coverage)
  endif()

  set(ZIP_PROGRAMS ${TEST_PROGRAMS} ${HOLE_USERS})

  foreach(PROGRAM IN LISTS ZIP_PROGRAMS)
    if (PROGRAM STREQUAL "ziptool_regress_nonrandom")
      add_executable(${PROGRAM} programs/ziptool_regress.c)
      target_link_libraries(${PROGRAM} zip_regress)
    else()
      add_executable(${PROGRAM} programs/${PROGRAM}.c)
      target_link_libraries(${PROGRAM} zip)
      
      if (ENABLE_COVERAGE)
        target_compile_options(${PROGRAM} PRIVATE -coverage)
        target_link_options(${PROGRAM} PRIVATE -coverage)
      endif()
    endif()
    target_include_directories(${PROGRAM} PRIVATE BEFORE ${PROJECT_SOURCE_DIR}/lib ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR})
    if (TARGET compat)
      target_link_libraries(${PROGRAM} compat)
    endif()
  endforeach()

  foreach(PROGRAM IN LISTS HOLE_USERS)
    target_sources(${PROGRAM} PRIVATE programs/regress_sources/source_hole.c)
  endforeach()

  foreach(PROGRAM ziptool_regress ziptool_regress_nonrandom)
    target_sources(${PROGRAM} PRIVATE ${DROP_RIGHTS_SOURCES})
  endforeach()

  foreach(PROGRAM IN LISTS FUZZ_PROGRAMS)
    target_sources(${PROGRAM} PRIVATE programs/fuzz_main.c)
  endforeach()

  add_executable(files_differ programs/files_differ.c)

  # for including ziptool.c
  target_include_directories(ziptool_regress PRIVATE BEFORE ${PROJECT_SOURCE_DIR}/src)
  target_include_directories(ziptool_regress_nonrandom PRIVATE BEFORE ${PROJECT_SOURCE_DIR}/src)


  add_custom_target(cleanup
      COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_BINARY_DIR}/regress -P ${PROJECT_SOURCE_DIR}/regress/support/cleanup.cmake
      )

  add_custom_target(testinput
    ALL
    VERBATIM
    COMMAND ${CMAKE_COMMAND} -E tar x ${PROJECT_SOURCE_DIR}/regress/data/manyfiles-zip.zip
    COMMAND ${CMAKE_COMMAND} -E tar x ${PROJECT_SOURCE_DIR}/regress/data/bigzero-zip.zip
    DEPENDS ${PROJECT_SOURCE_DIR}/regress/data/manyfiles-zip.zip ${PROJECT_SOURCE_DIR}/regress/data/bigzero-zip.zip
  )

  set_property(DIRECTORY PROPERTY ADDITIONAL_MAKE_CLEAN_FILES
    bigzero.zip
    manyfiles-133000.zip
    manyfiles-65536.zip
    manyfiles-fewer.zip
    manyfiles-more.zip
    manyfiles-zip64-modulo.zip
    manyfiles-zip64.zip
    manyfiles.zip
  )

  # set(ENV{srcdir} ${PROJECT_SOURCE_DIR}/regress)

  file(GLOB EXTRA_TESTS ${CMAKE_CURRENT_SOURCE_DIR}/*.test)
  foreach(FULL_CASE IN LISTS EXTRA_TESTS)
    get_filename_component(CASE ${FULL_CASE} NAME)
    add_test(NAME ${CASE} COMMAND ${NIHTEST} -v ${CASE})
    # TODO: add --bin-sub-directory $<CONFIG>
    set_tests_properties(${CASE} PROPERTIES SKIP_RETURN_CODE 77)
    set_tests_properties(${CASE} PROPERTIES ENVIRONMENT "PATH=${path}")
  endforeach()
endif(NIHTEST)

set(XFAIL_TESTS
#  zipcmp_zip_dir_slash.test
)

foreach(CASE ${XFAIL_TESTS})
  set_tests_properties(${CASE} PROPERTIES WILL_FAIL TRUE)
endforeach()

add_custom_target(check COMMAND ${CMAKE_CTEST_COMMAND})

configure_file(support/nihtest.conf.in nihtest.conf @ONLY)

if(ENABLE_COVERAGE)
  add_custom_target(coverage
          # gather data
          COMMAND ${LCOV} --directory . --capture --output-file coverage.info
          # generate report
          COMMAND ${GENHTML} --demangle-cpp -o coverage coverage.info WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
          COMMAND ${CMAKE_COMMAND} -E cmake_echo_color "Open coverage/index.html in browser to view results."
  )
endif()


# Generate zipsh_regress_commands.c from command definitions in source files
set(ZIPSH_REGRESS_COMMAND_SOURCES ${ZIPSH_REGRESS_SOURCES} ${ZIPSH_SOURCES_RELATIVE})

generate_command_table(
  OUTPUT_FILE zipsh_regress_commands.c
  SOURCES ${ZIPSH_REGRESS_COMMAND_SOURCES}
)

generate_command_table(
  OUTPUT_FILE sourcesh_commands.c
  SOURCES ${SOURCESH_SOURCES}
)
