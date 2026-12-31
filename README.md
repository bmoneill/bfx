<div align="center">
    <h1><b>bfx</b></h1>
    <h4>An extensible interpreter, compiler, and REPL for brainfuck-like languages</h4>
    <a href="https://github.com/bmoneill/bfx/actions/workflows/ci-linux.yml"><img src="https://github.com/bmoneill/bfx/actions/workflows/ci-linux.yml/badge.svg?branch=main" alt="Linux CI status" /></a>
    <a href="https://github.com/bmoneill/bfx/actions/workflows/ci-macos.yml"><img src="https://github.com/bmoneill/bfx/actions/workflows/ci-macos.yml/badge.svg?branch=main" alt="macOS CI status" /></a>
    <a href="https://github.com/bmoneill/bfx/actions/workflows/ci-windows.yml"><img src="https://github.com/bmoneill/bfx/actions/workflows/ci-windows.yml/badge.svg?branch=main" alt="Windows CI status" /></a>
    <a href="https://coveralls.io/github/bmoneill/bfx?branch=main"><img src="https://coveralls.io/repos/github/bmoneill/bfx/badge.svg?branch=main" alt="Coverage status" /></a>
    <a href="https://bmoneill.github.io/bfx"><img src="https://github.com/bmoneill/bfx/actions/workflows/doxygen.yml/badge.svg?branch=main" alt="Doxygen status" /></a>
    <a href="https://github.com/bmoneill/bfx/actions/workflows/clang-format.yml"><img src="https://github.com/bmoneill/bfx/actions/workflows/clang-format.yml/badge.svg?branch=main" alt="clang-format status" /></a>
</div>

## Table of Contents

- [Overview](#overview)
- [Comparison](#comparison)
- [Building](#building)
  - [Requirements](#requirements)
  - [Linux / macOS](#linux--macos)
- [Usage](#usage)
  - [General Interpreter Options](#general-interpreter-options)
  - [Compiler options](#compiler-options)
  - [Other options](#other-options)
  - [Supported Languages](#languages)
- [Testing](#testing)
- [Extending](#extending)
- [Screenshots](#screenshots)
- [Further Reading](#further-reading)
- [Bugs](#bugs)
- [License](#license)

## Overview

This is an interpreter, compiler, and REPL for the following Turing-complete esoteric
programming languages:

- [Brainfork](https://esolangs.org/wiki/Brainfork)
- [Brainfuck](https://esolangs.org/wiki/Brainfuck)
- [Grin](https://esolangs.org/wiki/Grin)
- [Pbrain](https://esolangs.org/wiki/Pbrain)
- [Weave](https://esolangs.org/wiki/Weave)

Most tape-based single-character instruction languages can be incorporated into
`libbfx` with relative ease (see [Extending](#extending)).

## Comparison

### Benchmarks

Run time against two optimizing interpreters,
[Tritium](https://github.com/rdebath/Brainfuck/tree/master/tritium) and
[SBFI](https://github.com/rinoldm/sbfi), in seconds (median of 5 runs):

| Program | bfx | Tritium | SBFI |
| --- | ---: | ---: | ---: |
| `Bench.b` | 0.76 | 0.002 | 0.003 |
| `Factor.b` | 5.3 | 0.34 | 0.45 |
| `Hanoi.b` | 18 | 0.017 | 0.083 |
| `Long.b` | 21 | 0.035 | 1.16 |
| `Mandelbrot.b` | 24 | 1.28 | 1.15 |

Measured in December 2026 on an Apple A18 Pro (arm64) under macOS, with the
programs and inputs from
[Tritium's test suite](https://github.com/rdebath/Brainfuck/tree/master/testing).
Tritium (commit `525d346`) ran in interpreter mode with 8-bit cells (`-r -b`),
and SBFI (commit `fbe432b`) was built with `cc -O3`.

### Multi-language interpreters

How `bfx` compares with other locally run tools that support several esoteric
languages: [Esoteric IDE](https://github.com/Timwi/EsotericIDE),
[Eso](https://github.com/Dash-Lambda/Eso),
[EsCo](https://sourceforge.net/projects/esco/), and
[weave.rb](https://esolangs.org/wiki/User:JayCampbell/weave.rb).

| Feature | bfx | Esoteric IDE | Eso | EsCo | weave.rb |
| --- | --- | --- | --- | --- | --- |
| Languages | 5 | 12 | 31 [^eso] | 8 | 7 [^variants] |
| brainfuck | Yes | Yes | Yes | Yes | Yes |
| Brainfork | Yes | No | No | No | Yes |
| pbrain | Yes | No | No | No | Yes |
| Grin | Yes | No | No | No | No |
| Weave | Yes | No | No | No | Yes |
| Some other languages | | Whitespace, Hexagony, Labyrinth | Befunge, Whitespace, Unlambda | Befunge-93, Whitespace, Ook | Braintwist, JumpFuck |
| Written in | C99 | C# | Scala | C++ | Ruby |
| License | MIT | MIT | MIT | GPL-2.0 | None stated |
| Interface | Command line | Windows GUI | Command shell | Command line | Command line |
| Language REPL | Yes (not Weave) | No | In progress | Not documented | No |
| Debugging | No | Breakpoints and stepping | In progress | Not documented | Execution trace |
| Compiler output | Native executable | Not documented | C++ or Scala source (brainfuck) | Not documented | Not documented |
| Year of last change | 2026 | 2024 | 2021 | 2014 | 2008 |

[^eso]: Eso's own count, which includes brainfuck substitutions such as Ook and
    Fluffle Puff, and Scala.
[^variants]: All of them are brainfuck dialects.

## Building

### Requirements

- [CMake](https://cmake.org/) 3.31.6 or newer (note that some distributions ship
  an older version; Ubuntu 24.04, for example, has 3.28.3).
- A C99 compiler with POSIX threads, such as GCC or Clang.
- [Ruby](https://www.ruby-lang.org/) and the
  [Unity](https://github.com/ThrowTheSwitch/Unity) submodule (only for
  [testing](#testing)).
- `gcc`, or the compiler named by `CC` (only for [compiling](#compiler-options)
  programs with `-c`).

### Linux / macOS

```shell
git clone --recursive https://github.com/bmoneill/bfx.git
cd bfx
cmake -S . -B build
cmake --build build
sudo cmake --install build
```

On Linux, run `sudo ldconfig` after installing so that other programs can find
`libbfx`.

## Usage

```shell
bfx [options...] [file]
```

### General Interpreter Options

- `-e eof_behavior`: Specify behavior when encountering EOF. Valid values are
  "zero" (the default, sets the current cell to zero),
  "decrement" (subtract one from the current cell), and
  "unchanged" (do not change the current cell).
- `-i`: Separate code from input using `!` (Note: Grin is not supported here).
- `-l language`: Specify the language to use (Default: brainfuck).
- `-r`: Run in interactive REPL mode (Note: Weave is not supported here).
- `-t tape_size`: Specify the size of the tape (default: 30000).

### Compiler Options

Note that these options require `gcc`, or the compiler named by `CC`, and the
`bfx` library and headers must be installed where the compiler searches for them
(see [Building](#building)). Compiled code may be run without the `bfx` library.

- `-c`: Compile the given program to a native binary.
- `-o output_file`: Specify the output file (default: '`./a.out`')

The C compiler is `gcc`, or the one named by the `CC` environment variable. If
set, `CFLAGS` replaces the default compile flags, and `LDFLAGS` is added when
linking.

### Other Options

- `-D`: Default to degrees instead of radians (Grin).
- `-h`, `--help`: Print usage information.
- `-P precision`: Specify the number of decimal places to print (Grin). Default
  is 4.
- `-v`: Print version information.

### Languages

- `brainfork`
- `brainfuck` (Default)
- `grin`
- `pbrain`
- `weave`

pbrain procedure calls can be nested 256 deep. Defining a procedure again keeps
the first definition.

If `file` is not specified, `bfx` will read source code from standard input.

## Testing

Tests can be run with:

```shell
cmake -S . -B build -DTEST=ON
cmake --build build
ctest --test-dir build
```

If you cloned the repository without `--recursive`, fetch the Unity submodule
first with `git submodule update --init`.

## Extending

It is possible to add support for new languages pretty easily by following these
steps:

1. Create a new source and header file for the language in [libbfx/src/langs](https://github.com/bmoneill/bfx/tree/main/libbfx/src/langs).
2. Implement the language using the conventional init and run functions and
   operations array (see [libbfx/src/langs/brainfuck.c](https://github.com/bmoneill/bfx/blob/main/libbfx/src/langs/brainfuck.c)
   and [libbfx/src/langs/brainfuck.h](https://github.com/bmoneill/bfx/blob/main/libbfx/src/langs/brainfuck.h)).
3. Add the source and header files to [libbfx/CMakeLists.txt](https://github.com/bmoneill/bfx/blob/main/libbfx/CMakeLists.txt).
4. Add `BFX_LANG_name` to the `BFX_Language` enum in [libbfx/src/bfx.h](https://github.com/bmoneill/bfx/blob/main/libbfx/src/bfx.h).
5. Include the header and add a `BFX_LANG(name)` macro to the list in
   [libbfx/src/interpret.c](https://github.com/bmoneill/bfx/blob/main/libbfx/src/interpret.c).
6. Update `get_language()` in [bfx/src/main.c](https://github.com/bmoneill/bfx/blob/main/bfx/src/main.c): add the language's
   name to the `langs` array, and increase the array size and loop bound to match.

## Screenshots

`bfx` running [sierpinski.b](https://brainfuck.org/sierpinski.b)

<img src="https://oneill.sh/img/bfx-sierpinski.png" alt="bfx sierpinski" style="max-width: 100%;" />

## Further Reading

- [Esolang Wiki](https://esolangs.org/wiki/Brainfuck)
- [brainfuck.org](https://brainfuck.org/)

## Bugs

If you find a bug, submit an issue, PR, or email me with a description and/or patch.

## License

Copyright (c) 2022-2026 Ben O'Neill <ben@oneill.sh>. This work is released under
the terms of the MIT License. See [LICENSE](https://github.com/bmoneill/bfx/blob/main/LICENSE) for the license terms.
