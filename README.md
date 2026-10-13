# hcCore

The small base [hyperpac](../hyperpac) and other projects build on: physical and numerical constants
(`engine/hcConstants.h`), string, file and console helpers (`engine/hcTools.h`), dates and times with leap seconds
(`hcDate`, `engine/hcTime.h`), two containers (`engine/hcSortedList.h`, `engine/hcSet.h`), a plain graph with A*
search (`engine/math/hcGraph.h`) and a constraint satisfaction solver on it (`engine/hcCSP.h`). C++20, the standard
library only.

The paths are hyperpac's (`engine/...`), so code that includes `"engine/hcTools.h"` builds against hcCore
unchanged, with `-I` pointing at it.

## Using it

A project takes hcCore as a git subtree - its files are part of the project, a clone needs nothing else:

```sh
git subtree add  --prefix=extern/hcCore <hcCore repository> <tag> --squash   # once
git subtree pull --prefix=extern/hcCore <hcCore repository> <tag> --squash   # to update
```

and its Makefile says `CORE := extern/hcCore`, `include $(CORE)/hcCore.mk`, adds `$(CORE_DEFINES)`, `-I$(CORE)`
and builds `$(CORE_SRCS)` with its own sources. Changes to hcCore are made here, tagged, and pulled by the projects.

## Building and testing

```sh
make check        # the tests (GoogleTest)
make check-asan   # under AddressSanitizer and UndefinedBehaviorSanitizer
```

## Origin

Extracted from hyperpac, where it was refactored unit by unit in 2026; the record of that refactoring
(`refactor/units/engine/<unit>/`) stays in hyperpac.

## Licence

Open source; the licence is not chosen yet. Until a `LICENSE` file is added, no licence is granted.
