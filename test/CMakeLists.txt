function(add_bfx_test name)
  set(test_src "${CMAKE_CURRENT_SOURCE_DIR}/test_${name}.c")
  set(runner_src "${CMAKE_CURRENT_BINARY_DIR}/test_${name}_runner.c")

  add_custom_command(
        OUTPUT ${runner_src}
        COMMAND ruby ${CMAKE_SOURCE_DIR}/external/Unity/auto/generate_test_runner.rb ${test_src} ${runner_src}
        DEPENDS ${test_src} ${CMAKE_SOURCE_DIR}/external/Unity/auto/generate_test_runner.rb
        COMMENT "Generating ${runner_src}"
    )

  # Define the test executable
  add_executable(${name}_tests ${test_src} ${runner_src})
  target_include_directories(${name}_tests PRIVATE ../libbfx/src)
  target_compile_definitions(${name}_tests PRIVATE BFX_EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples/")
  target_link_libraries(${name}_tests bfx_instrumented Unity)

  # Register as a CTest test
  add_test(NAME ${name} COMMAND ${name}_tests)

  # The tests do not tear down the interpreter state they build, so leak
  # detection would report the tests themselves
  set_tests_properties(${name} PROPERTIES ENVIRONMENT ASAN_OPTIONS=detect_leaks=0)
endfunction()

add_bfx_test(bfx)
add_bfx_test(compile)
add_bfx_test(util)

add_bfx_test(brainfork)
add_bfx_test(brainfuck)
add_bfx_test(grin)
add_bfx_test(pbrain)
add_bfx_test(weave)
