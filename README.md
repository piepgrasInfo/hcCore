# hcCore

The small base [hyperpac](../hyperpac) and other projects build on: physical and numerical constants
(`engine/hcConstants.h`), string, file and console helpers (`engine/hcTools.h`), dates and times with leap seconds
(`hcDate`, `engine/hcTime.h`), two containers (`engine/hcSortedList.h`, `engine/hcSet.h`), a plain graph with A*
search (`engine/math/hcGraph.h`), a constraint satisfaction solver on it (`engine/hcCSP.h`), and the logging sink
the `PRINTMSG`/`PRINTERR` macros write through (`engine/hcSink.h`). C++20, the standard library only.

**Messages go through a sink.** With nothing installed they reach stdout and stderr exactly as before; a program that
embeds hcCore (a service, a test) installs its own `hcSink` — `hcScopedSink` for a scope, `hcNullSink` for silence —
and nothing else in hcCore writes to the streams except the `dump()` debugging printers.

**The CSP search is set by `hcCSP_searchOptions`** (v1.2.0). Its defaults are the plain chronological backtracking
of before — the first unassigned variable, its values in order, the first solution — so existing problems search as
they did. The options switch on minimum remaining values with a degree tie-break, a value-ordering callback,
forward checking, a cost with branch and bound (a bound and a lower-bound hook), node and time limits, and callbacks
for each assignment, undo and kept solution; `solve(options)` returns an `hcCSP_searchResult`. Constraints are
extensional (a `relation`) or intensional (override `allows()`, and for speed `forwardCheck()` and the
`assigned()`/`unassigned()` hooks); one of arity 1 narrows its variable's domain. The search works on one assignment
with a trail it undoes on backtracking, and decides only from the variables' and values' order.

The paths are hyperpac's (`engine/...`), so code that includes `"engine/hcTools.h"` builds against hcCore
unchanged, with `-I` pointing at it.

## Using it

A project takes hcCore as a git subtree - its files are part of the project, a clone needs nothing else:

```sh
git subtree add  --prefix=extern/hcCore <hcCore repository> <tag> --squash   # once
git subtree pull --prefix=extern/hcCore <hcCore repository> <tag> --squash   # to update
```

and its Makefile says `CORE := extern/hcCore`, `include $(CORE)/hcCore.mk`, adds `$(CORE_DEFINES)`, `-I$(CORE)`
and builds `$(CORE_SRCS)` with its own sources. With CMake, `add_subdirectory(extern/hcCore)` and link the static
library `hcCore` (it carries the include path, C++20 and `hcFloat=double`); `HCCORE_TESTS=OFF` leaves the tests out.
Changes to hcCore are made here, tagged, and pulled by the projects.

## Building and testing

```sh
make check        # the tests (GoogleTest)
make check-asan   # under AddressSanitizer and UndefinedBehaviorSanitizer

cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build   # the same tests, one ctest each
```

## Origin

Extracted from hyperpac, where it was refactored unit by unit in 2026; the record of that refactoring
(`refactor/units/engine/<unit>/`) stays in hyperpac.

## Licence

MIT — see `LICENSE`.
