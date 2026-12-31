# hcCore

[![CI](https://github.com/piepgrasInfo/hcCore/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/piepgrasInfo/hcCore/actions/workflows/ci.yml)

The small base [hyperpac](https://github.com/piepgrasInfo/hyperpac) and other projects build on: physical and
numerical constants (`engine/hcConstants.h`), string, file and console helpers (`engine/hcTools.h`), dates and times
with leap seconds (`hcDate`, `engine/hcTime.h`), two containers (`engine/hcSortedList.h`, `engine/hcSet.h`), a plain
graph and a weighted, directed one (`engine/math/hcGraph.h`), a constraint satisfaction solver on the plain one
(`engine/hcCSP.h`), and the logging sink the `PRINTMSG`/`PRINTERR` macros write through (`engine/hcSink.h`). C++23,
the standard library only.

**Messages go through a sink.** With nothing installed they reach stdout and stderr exactly as before; a program that
embeds hcCore (a service, a test) installs its own `hcSink` - `hcScopedSink` for a scope, `hcNullSink` for silence -
and nothing else in hcCore writes to the streams except the `dump()` debugging printers and `printInt128()`, which
write to stdout.

**The CSP search is set by `hcCSP_searchOptions`** (v1.2.0). Its defaults are the plain chronological backtracking
of before - the first unassigned variable, its values in order, the first solution - so existing problems search as
they did. The options switch on minimum remaining values with a degree tie-break, a value-ordering callback,
forward checking, a cost with branch and bound (a bound and a lower-bound hook), node and time limits, and callbacks
for each assignment, undo, removed and restored value (`onRemove`, `onRestore`) and kept solution; `solve(options)`
returns an `hcCSP_searchResult`. Constraints are extensional (a `relation`) or intensional (override `allows()`, and
for speed `forwardCheck()` and the `assigned()`/`unassigned()` hooks); one of arity 1 narrows its variable's domain.
The search works on one assignment with a trail it undoes on backtracking, and decides only from the variables' and
values' order.

The paths are hyperpac's (`engine/...`), so code that includes `"engine/hcTools.h"` builds against hcCore
unchanged, with `-I` pointing at it.

## Requirements

A 64-bit GCC (13 or newer) or Clang (18 or newer) with C++23, on Linux - tested with GCC 13.4 and 15.2 and with
Clang 18.1; `engine/hcTime.h` uses `__int128`, so MSVC is not supported. For the tests GoogleTest (the CMake build
asks for 1.14 or newer) and, optionally, `pkg-config`; for the CMake build CMake 3.28 or newer, and Ninja for the line
shown below.

```sh
sudo apt install g++ make pkg-config cmake ninja-build libgtest-dev   # Debian 13, Ubuntu 24.04
sudo pacman -S gcc make pkgconf cmake ninja gtest                     # Arch
```

`hcFloat`, the floating point type of the percentiles and of `toStr()`, is `double` unless the build defines it
otherwise (`-DhcFloat=...`) - then for hcCore's sources and for everything built against them alike. `hcCore.mk`'s
`CORE_DEFINES` and the CMake target carry `-DhcFloat=double`.

## Using it

A project takes hcCore as a git subtree - its files are part of the project, a clone needs nothing else:

```sh
git subtree add  --prefix=extern/hcCore https://github.com/piepgrasInfo/hcCore.git <tag> --squash   # once
git subtree pull --prefix=extern/hcCore https://github.com/piepgrasInfo/hcCore.git <tag> --squash   # to update
```

and its Makefile says `CORE := extern/hcCore`, `include $(CORE)/hcCore.mk`, adds `$(CORE_DEFINES)`, `-I$(CORE)`
and builds `$(CORE_SRCS)` with its own sources, as C++23 (`-std=c++23`) or later. With CMake,
`add_subdirectory(extern/hcCore)` and link the static library `hcCore` (it carries the include path, C++23 and
`hcFloat=double`); `HCCORE_TESTS=OFF` leaves the tests out.
Without a subtree, CMake's `FetchContent` fetches a release tag from `v1.1.0` on (`v1.0.0` has no `CMakeLists.txt`):

```cmake
include(FetchContent)
set(HCCORE_TESTS OFF)   # without hcCore's tests, which need GoogleTest
FetchContent_Declare(hcCore GIT_REPOSITORY https://github.com/piepgrasInfo/hcCore.git GIT_TAG <tag>)
FetchContent_MakeAvailable(hcCore)
```

Changes to hcCore are made in hcCore itself, tagged, and pulled by the projects.

## Building and testing

```sh
make check        # the tests (GoogleTest)
make check-asan   # under AddressSanitizer and UndefinedBehaviorSanitizer

cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build   # the same tests, one ctest each
```

## Versions

Releases are the tags `vX.Y.Z`; `CHANGELOG.md` says what each brought.

## Contributing

Bug reports and questions are welcome as issues; pull requests are not merged - `CONTRIBUTING.md` says why.

## Origin

Extracted from hyperpac, where it was refactored unit by unit in 2026; the record of that refactoring
(`refactor/units/engine/<unit>/`) stays in hyperpac.

## Licence

MIT - see `LICENSE`.
