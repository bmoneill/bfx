cmake_minimum_required(VERSION 3.31.6)

set(BFX_BINARY_NAME bfx-bin)

include_directories(../libbfx/src)
add_executable(${BFX_BINARY_NAME} src/main.c)
target_link_libraries(${BFX_BINARY_NAME} PRIVATE bfx)

set_target_properties(${BFX_BINARY_NAME} PROPERTIES OUTPUT_NAME bfx)
install(FILES bfx.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(TARGETS ${BFX_BINARY_NAME} RUNTIME DESTINATION bin)

if(TEST)
  add_test(
    NAME cli
    COMMAND ${CMAKE_COMMAND}
      -DBFX=$<TARGET_FILE:${BFX_BINARY_NAME}>
      -DLIB_DIR=$<TARGET_FILE_DIR:bfx>
      -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/test_cli
      -P ${PROJECT_SOURCE_DIR}/test/test_cli.cmake
  )
endif()
