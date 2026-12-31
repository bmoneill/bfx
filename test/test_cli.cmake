# End-to-end tests for the bfx command-line tool.
#
# Run by CTest with -DBFX=<binary> -DLIB_DIR=<libbfx directory>
# -DWORK_DIR=<scratch directory>.

cmake_minimum_required(VERSION 3.31.6)

# Windows has no runtime search path, so the DLL must be found through PATH.
if(CMAKE_HOST_WIN32)
  set(ENV{PATH} "${LIB_DIR};$ENV{PATH}")
endif()

file(MAKE_DIRECTORY "${WORK_DIR}")

# Runs bfx with the arguments after `expected`, feeding it `input` on standard input.
# The exit status must equal `status`, and standard output must equal `expected`
# unless `expected` is "*".
function(expect name status input expected)
  file(WRITE "${WORK_DIR}/stdin" "${input}")
  execute_process(
    COMMAND "${BFX}" ${ARGN}
    WORKING_DIRECTORY "${WORK_DIR}"
    INPUT_FILE "${WORK_DIR}/stdin"
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
    RESULT_VARIABLE result
    TIMEOUT 10
  )
  string(REPLACE "\r\n" "\n" out "${out}")

  if(NOT result STREQUAL status)
    message(SEND_ERROR "${name}: expected exit status ${status}, got ${result}\n${err}")
  elseif(NOT expected STREQUAL "*" AND NOT out STREQUAL expected)
    message(SEND_ERROR "${name}: expected output '${expected}', got '${out}'")
  endif()
endfunction()

# Written here rather than read from examples/ so that a CRLF checkout cannot change them
file(WRITE "${WORK_DIR}/cat.b" ",[.,]")
file(WRITE "${WORK_DIR}/cat-separated.b" ",[.,]!Hello world")
file(WRITE "${WORK_DIR}/plus.b" "+")
file(WRITE "${WORK_DIR}/unmatched.b" "[")
file(WRITE "${WORK_DIR}/one.g" "}:")
set(print_a "++++++++[>++++++++<-]>+.")
file(WRITE "${WORK_DIR}/print_a" "${print_a}")

# Input
expect("cat" 0 "hello\n" "hello\n" cat.b)
expect("separate input" 0 "" "Hello world" -i cat-separated.b)

# Source code from standard input
string(REPEAT "x" 10000 padding)
expect("source from stdin" 0 "${print_a}" "A")
expect("long source from stdin" 0 "${padding}${print_a}" "A")
expect("separate input from stdin" 0 ",[.,]!abc" "abc" -i)
expect("empty source from stdin" 0 "" "")
expect("bad source from stdin" 1 "[" "*")

# Exit status
expect("missing file" 1 "" "*" nope.b)
expect("unmatched bracket" 1 "" "*" unmatched.b)
expect("REPL" 0 "+\n" "*" -r)
expect("REPL with a path" 1 "" "*" -r plus.b)
expect("REPL with separate input" 1 "" "*" -r -i)

# Output that cannot be written, here because standard output is closed
if(NOT CMAKE_HOST_WIN32)
  foreach(args print_a --help)
    execute_process(
      COMMAND sh -c "\"$0\" ${args} >&-" "${BFX}"
      WORKING_DIRECTORY "${WORK_DIR}"
      ERROR_VARIABLE err
      RESULT_VARIABLE result
      TIMEOUT 10
    )
    if(NOT result STREQUAL 1)
      message(SEND_ERROR "closed stdout (${args}): expected exit status 1, got ${result}\n${err}")
    endif()
  endforeach()
endif()

# Grin options
expect("precision" 0 "" "1.00" -l grin -P 2 one.g)
expect("zero precision" 0 "" "1" -l grin -P 0 one.g)
expect("precision before language" 0 "" "1.00" -P 2 -l grin one.g)
expect("default precision" 0 "" "1.0000" -l grin one.g)
expect("degrees" 0 "" "1.0000" -D -l grin one.g)
foreach(value abc -1 2x "")
  expect("precision '${value}'" 1 "" "*" -l grin "-P${value}" one.g)
endforeach()
expect("missing precision" 1 "" "*" -l grin -P)
foreach(language brainfuck brainfork pbrain)
  expect("precision ignored by ${language}" 0 "" "A" -P 2 -l ${language} print_a)
endforeach()

# Tape size
expect("tape size" 0 "" "" -t 1 plus.b)
foreach(value 0 -1 abc 5x " 5" 99999999999999999999)
  expect("tape size '${value}'" 1 "" "*" -t "${value}" plus.b)
endforeach()

# Help and removed options
foreach(option -h --help)
  execute_process(COMMAND "${BFX}" ${option} OUTPUT_VARIABLE out RESULT_VARIABLE result)
  if(NOT result STREQUAL 0 OR NOT out MATCHES "^Usage: .*--help")
    message(SEND_ERROR "${option}: expected help text, got ${result}: '${out}'")
  endif()
endforeach()
foreach(option -d -s -G -p -w -Y)
  expect("removed option ${option}" 1 "" "*" ${option} plus.b)
endforeach()
