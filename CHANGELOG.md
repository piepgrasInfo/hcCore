# Changelog

hcCore's version is the `VERSION` of `project(hcCore VERSION ...)` in `CMakeLists.txt` and the release tag
`vX.Y.Z` that carries it. Nothing in the sources reads it; a project that holds hcCore takes a tag.

## 1.3.0 - C++23 (2026-12-20)

hcCore is compiled as C++23. No signature changes; of the library's sources only `engine/hcTools.cpp` changes, and
the headers are those of 1.2.1.

- **The language standard is C++23**: the Makefile compiles with `-std=c++23`, and the CMake target `hcCore`
  carries `cxx_std_23`, so a project that links it is compiled as C++23 or later. **A project that builds hcCore's
  sources with its own Makefile (`hcCore.mk`) compiles them with `-std=c++23` or later**: as C++20,
  `engine/hcTools.cpp` no longer compiles. The headers still compile as C++20.
- `changeEndian()` is `std::byteswap()`, and `strParser()` and `strParser_singleDiv()` ask
  `std::string::contains()` whether a character is a divider; what they return is unchanged.
- The README's requirements: GCC 13 or Clang 18 or newer, the versions the workflow builds with on Ubuntu 24.04.
- Tested with GCC 13.4 and 15.2 and with Clang 18.1 (with the standard libraries of GCC 13 and 14): `make check`,
  `make check-asan` and the CMake build with ctest. `make check`: 10 binaries, 191 tests.

## 1.2.1 - the public repository (2026-12-05)

What someone finds who comes to <https://github.com/piepgrasInfo/hcCore>, and the defects that were found on the way
there. Against 1.2.0 the library's sources change in `engine/hcCSP.cpp`, `engine/hcCSP.h`, `engine/hcSet.h`,
`engine/hcTime.cpp`, `engine/hcTools.cpp`, `engine/hcTools.h` and `engine/math/hcGraph.cpp`; no signature changes.
First what a program that uses hcCore meets, then the repository.

- **Boost is no longer needed.** `engine/hcTime.cpp` had included Boost's Format and Date_Time since 1.0.0, while
  the README said "the standard library only": without Boost's headers the build stopped at the first include.
  `hcDate::now()` reads `std::chrono::system_clock`, in microseconds as before, and `toString()`,
  `toSpiceString()` and `getTOD()` are written with `std::snprintf`.
- Fixed with it: the three strings followed the global C++ locale. Under one that groups digits (`de_DE.UTF-8`) the
  year came out as "2.026", and the timestamp did not parse back.
- **`hcFloat` has a default**: `engine/hcTools.h` defines it as `double` unless the build does. A translation unit
  that includes hcCore's headers without `-DhcFloat=double` no longer stops at "'hcFloat' does not name a type". A
  build that wants another type defines it for hcCore's sources and for everything built against them alike. It has
  to be a macro (`-DhcFloat=float`): a type alias `hcFloat` declared before the include, which 1.2.0 accepted, is
  now overridden by the default, without a message.
- **Changed: `hcCSP_graph::solve()` refuses a problem with a constraint that is not initialised** - its
  `initialize()` was not called, or refused it: it reports the constraint by name and searches nothing (`found` and
  `complete` are false). Before, the plain search followed a null pointer, and forward checking ignored the
  constraint and could return an assignment that violates it.
- **Fixed: `hcCSP_graph::removeConstraint()` and `removeVariable()`** deleted the node and left its address with its
  neighbours, and the next `solve()` read freed memory. Changed: a removed constraint is detached from its variables
  first, and `removeVariable()` removes and deletes the constraints the variable is part of, before the variable. The
  variable leaves the working assignment as well. As before, the `solution` of an earlier `solve()` still lists a
  removed variable until the next `solve()` discards it.
- **Fixed: moving an `hcSet`, `hcSetStorage` or `hcDualSet`** left the moved-from object claiming its slots. A
  `std::vector` of weighted graph nodes crashed when it grew, and an append to a moved-from set wrote out of bounds.
  A moved-from set is empty and can be used again; move assignment of an `hcSetStorage` destroys what the target
  held, which it used to leak.
- Fixed: `getInt()` and `getIntLE()` overflowed a signed `int` when the most significant byte was 0x80 or more
  (undefined behaviour; the results seen were right).
- Fixed: `numTabEntries()` did not return for an empty line or an empty divider; it returns 0.
- Fixed: the edge counters of `hcGraphNode_YdirYweight` read out of bounds for a node without slots (built with 0, or
  cleared); they answer 0.
- **The copyright line** in `LICENSE`: Copyright (c) 2010-2026 Dr. Martin A. Kruse. The licence is MIT, as before.
- **The CMake build no longer scans the sources for C++ modules**, of which hcCore has none
  (`CMAKE_CXX_SCAN_FOR_MODULES` is off): with Ninja and a Clang that comes without `clang-scan-deps` - Ubuntu
  24.04's `clang` package - the README's CMake line failed.
- **The README names what a build needs** ("Requirements"): the compilers hcCore was tested with, GoogleTest, CMake
  and Ninja, the packages on Debian, Ubuntu and Arch, and `hcFloat`. New there as well: CMake's
  `FetchContent`, the callbacks `onRemove` and `onRestore`, and `printInt128()` among what writes to stdout.
- Fixed in the README: "a plain graph with A* search" - `engine/math/hcGraph.h` holds a plain graph and a weighted,
  directed one, and the A* search that walks the second is hyperpac's (`engine/hcNode`); the link to hyperpac, a
  relative path, is its public address.
- `CHANGELOG.md`, this file. `CONTRIBUTING.md`: issues are welcome, pull requests are not merged.
- `.github/workflows/ci.yml`: on GitHub, `make check`, `make check-asan` and the CMake build with ctest run on
  Ubuntu 24.04, with g++ and with clang++.
- The Makefile's header names clang++; the first comment line of `tests/test_hcCSP_search.cpp` no longer cites a
  document that is not published.
- `tests/test_hcFloat.cpp`, 1 test, and 18 more tests in six of the other binaries. `make check`: 10 binaries, 191
  tests.

## 1.2.0 - the solver's search (2026-10-17)

The constraint satisfaction solver gets a search that can be set, and constraints that are code. A problem that
called `solve()` searches as it did.

- **`hcCSP_searchOptions`** and `hcCSP_graph::solve(const hcCSP_searchOptions &)`, which returns an
  `hcCSP_searchResult` (`found`, `complete`, `nodeLimitReached`, `deadlineReached`, `nodes`, `solutions`, `cost`).
  The defaults are the search of 1.1.0 - the first unassigned variable, its values in increasing order, no
  propagation, the first solution -, and `solve()` without options is that search. The options: `order`
  (`variableOrder::mrvDegree`: minimum remaining values, ties by degree), `valueOrder`, `forwardChecking`, `cost`
  with `lowerBound` and `bound` (branch and bound), `nodeLimit`, `deadline` with `checkEvery`, and the callbacks
  `onAssign`, `onUnassign`, `onRemove`, `onRestore` and `onSolution`.
- **Intensional constraints**: `hcCSP_constraintNode::allows()` is virtual - the default looks the combination up in
  `relation` -, with `allowsValue()`, `forwardCheck()` on the new `hcCSP_propagator`, the hooks `assigned()` and
  `unassigned()`, and `positionOf()`. `hcCSP_unassigned` is the value of a variable that has none.
- **Unary constraints**: `hcCSP_graph::initialize()` removes from a variable's domain what a constraint of arity 1
  refuses.
- Implemented, having been declared only: `hcCSP_variableNode::getLeastConstrainingValue()` (now `[[nodiscard]]`)
  and `hcCSP_constraintNode::enforceGeneralizedArcConsistency()` (returns `bool`), which was declared under the
  misspelt name `enforceGeneralizedArcConsitency()` and returned nothing.
- Removed: `hcCSP_graph::recursiveBacktracking(uint)` - the search is `solve()`'s own now -;
  `hcCSP_graph::solutionReachable()` and the misspelt declaration, both never implemented, so that no program can
  have linked them.
- Changed: the search works on one assignment and undoes a trail when it backtracks; `hcCSP_graph::assignments`
  holds that one assignment, no longer one per depth. `hcCSP_constraintNode::consistencyCheck()` asks `allows()`.
  The search's level-3 messages read differently ("solution found after N nodes").
- `tests/test_hcCSP_search.cpp`, 15 tests. `make check`: 9 binaries, 172 tests.

## 1.1.0 - the sink, CMake, the licence (2026-10-15)

- **`engine/hcSink.h`**: `PRINTMSG` and `PRINTERR` no longer write to `std::cout` and `std::cerr` themselves; they
  hand the message to the process's current sink, `hcSink::current()`. With nothing installed that is
  `hcStreamSink`, which writes what the macros wrote - messages to stdout, errors to stderr. `hcSink::install()`
  installs another, `hcScopedSink` for a scope; `hcNullSink` discards.
- `printHexCodedInt()` reports through the sink, as a level-0 message with the same text; it was a `printf`.
- `engine/hcTools.h` includes `engine/hcSink.h`, and `CORE_SRCS` in `hcCore.mk` gains `engine/hcSink.cpp`: **a
  project that lists hcCore's sources itself adds that file**.
- **CMake**: `CMakeLists.txt` beside the Makefile, which stays the reference - the static library `hcCore` (it
  carries the include path, C++20 and `hcFloat=double`), and with `HCCORE_TESTS` (on by default) every test case
  registered with ctest as `hcCore.<suite>.<case>`.
- **The licence: MIT** (`LICENSE`).
- Fixed: the test `hcSortedList.FindAndRemoveByIdentity` relied on the order in which one `EXPECT_EQ` evaluates its
  two arguments, and failed with Clang.
- `tests/test_hcSink.cpp`, 10 tests. `make check`: 8 binaries, 157 tests.

## 1.0.0 - extracted from hyperpac (2026-10-13)

- The seven units as hyperpac 0.4 had them - `hcConstants`, `hcTools`, `hcTime`, `hcSortedList`, `hcSet`,
  `hcGraph` (`engine/math/`), `hcCSP` - under hyperpac's paths (`engine/...`), with their GoogleTest suites, a
  Makefile (`make check`, `make check-asan`) and `hcCore.mk` for the projects' Makefiles. Their earlier history is
  hyperpac's.
- `make check`: 7 binaries, 147 tests.
