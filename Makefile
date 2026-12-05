# hcCore: GNU make, g++ or clang++ with C++20, GoogleTest for the tests.
#
#   make              the tests' binaries
#   make check        the tests
#   make check-asan   the tests under AddressSanitizer and UndefinedBehaviorSanitizer
#
# hcCore itself: its sources are CORE_SRCS (hcCore.mk), which projects build with theirs.

CORE        := .
include $(CORE)/hcCore.mk

CXX         ?= g++
CXXFLAGS    := -std=c++20 -O0 -g -Wall -Wextra -Wpedantic $(CORE_DEFINES) -I. $(if $(filter .,$(CORE)),,-I$(CORE)) \
               $(shell pkg-config --cflags gtest 2>/dev/null)
SAN_FLAGS   := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
GTEST_LIBS  := $(shell pkg-config --libs gtest_main gtest 2>/dev/null || echo -lgtest_main -lgtest) -lpthread

SRCS        := $(wildcard src/*.cpp) $(patsubst ./%,%,$(CORE_SRCS))
TESTS       := $(patsubst tests/test_%.cpp,%,$(wildcard tests/test_*.cpp))

OBJ         := $(patsubst %.cpp,bin/obj/%.o,$(SRCS))
OBJ_ASAN    := $(patsubst %.cpp,bin/asan/obj/%.o,$(SRCS))
TEST_BINS   := $(addprefix bin/test_,$(TESTS))
ASAN_BINS   := $(addprefix bin/asan/test_,$(TESTS))

all: $(TEST_BINS)

bin/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

bin/asan/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SAN_FLAGS) -MMD -MP -c -o $@ $<

bin/test_%: bin/obj/tests/test_%.o $(OBJ)
	$(CXX) -o $@ $^ $(GTEST_LIBS)

bin/asan/test_%: bin/asan/obj/tests/test_%.o $(OBJ_ASAN)
	$(CXX) $(SAN_FLAGS) -o $@ $^ $(GTEST_LIBS)

# the tests run from bin/, as hyperpac's do
check: $(TEST_BINS)
	@status=0; for t in $(TEST_BINS); do ( cd bin && ./$${t#bin/} ) || status=1; done; exit $$status

check-asan: $(ASAN_BINS)
	@status=0; for t in $(ASAN_BINS); do ( cd bin && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1 \
		./$${t#bin/} ) || status=1; done; exit $$status

clean:
	rm -rf bin

.PHONY: all check check-asan clean
.PRECIOUS: bin/obj/%.o bin/asan/obj/%.o
-include $(shell find bin -name '*.d' 2>/dev/null)
