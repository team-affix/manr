# ==============================================================================
# Toolchain
# ==============================================================================

MAKEFLAGS += -j$(shell nproc)

CXX      = g++
DEPFLAGS = -MMD -MP
AR       = ar
ARFLAGS  = rcs

PACKAGE_INCLUDES = $(addprefix -I,$(sort $(wildcard modules/*/hpp solvers/*/hpp)))

# A braced list of bits put where a bit_column goes, `.output = {true}`, would quietly fill its row count and leave its
# words empty: a missing field initializer is an error.
CXXFLAGS = -std=c++20 -Wall -Wextra -Werror=missing-field-initializers -I. -Icore/hpp $(PACKAGE_INCLUDES) \
           -Imultiprecision/include -Iboost_config/include -Imcts/core/hpp $(DEPFLAGS)

DEBUG_CXXFLAGS      = -DDEBUG -g
DEBUG_FAST_CXXFLAGS = -DDEBUG -g -O3
RELEASE_CXXFLAGS    = -O3

GTEST_CPPFLAGS = \
    -Igoogletest/googletest/include -Igoogletest/googlemock/include \
    -Igoogletest/googletest -Igoogletest/googlemock
GTEST_SRC = googletest/googletest/src/gtest-all.cc googletest/googlemock/src/gmock-all.cc

# ==============================================================================
# Sources  (discovered, so a new file, domain or solver never needs registering here)
# ==============================================================================

LIBRARY_SRC      = $(shell find core/cpp modules/*/cpp solvers/*/cpp mcts/core/cpp -name '*.cpp' 2>/dev/null | sort)
CORE_TEST_SRC    = $(shell find core/test -name '*.cpp' 2>/dev/null | sort)
MODULES_TEST_SRC = $(shell find modules/test modules/*/test -name '*.cpp' 2>/dev/null | sort)
SOLVERS_TEST_SRC = $(shell find solvers/test solvers/*/test -path '*/benchmark' -prune -o -name '*.cpp' -print 2>/dev/null | sort)
BENCHMARK_SRC    = solvers/test/main.cpp $(shell find solvers/*/test/benchmark -name '*.cpp' 2>/dev/null | sort)

# $(call objs,<variant>,<sources>) -> build/obj/<variant>/<source path>.o
objs = $(patsubst %,build/obj/$(1)/%.o,$(basename $(2)))

# ==============================================================================
# Targets
# ==============================================================================

.PHONY: all library core_debug core_debug_fast run_tests run_benchmark run_valgrind clean

all: library core_debug_fast

library: build/libmanr.a

core_debug:      build/core_debug build/modules_debug build/solvers_debug
core_debug_fast: build/core_debug_fast build/modules_debug_fast build/solvers_debug_fast

run_tests: core_debug_fast
	./build/core_debug_fast
	./build/modules_debug_fast
	./build/solvers_debug_fast

# The benchmark: composite problems solved end to end, optimized, with held-out checks. Not part of run_tests.
run_benchmark: build/benchmark
	./build/benchmark

# Memory check: any lost block or memory error fails the run. Still-reachable blocks are Google Mock's own statics.
VALGRIND = valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect,possible --error-exitcode=1

# The tests run under Valgrind: a fixed subset of the normal tests, one gtest filter per binary, on the optimised
# debug binaries. Every test whose code moves, drops or owns memory belongs here; a test left out only repeats what
# another here covers and costs minutes under Valgrind (each side by side run of two solvers but the smallest).
CORE_VALGRIND_TESTS    = *
MODULES_VALGRIND_TESTS = *
SOLVERS_VALGRIND_TESTS = *-RichterTabledRuntimeIntegrationTest.MovesAsThePlainRuntimeDoesOnTheTwoBitAdder:$\
RichterTabledRuntimeIntegrationTest.MovesAsThePlainRuntimeDoesWhenHelperMovesAreFrequent:$\
RichterTabledRuntimeIntegrationTest.MovesAsThePlainRuntimeDoesOnASampledFourBitAdderUnderManySeeds:$\
RichterTabledRuntimeIntegrationTest.MovesAsThePlainRuntimeDoesOnASampledThreeBitMultiplier

run_valgrind: core_debug_fast
	$(VALGRIND) ./build/core_debug_fast --gtest_filter='$(CORE_VALGRIND_TESTS)'
	$(VALGRIND) ./build/modules_debug_fast --gtest_filter='$(MODULES_VALGRIND_TESTS)'
	$(VALGRIND) ./build/solvers_debug_fast --gtest_filter='$(SOLVERS_VALGRIND_TESTS)'

clean:
	rm -rf build

# ==============================================================================
# Library and test binaries, per variant
# ==============================================================================

# $(1) variant name, $(2) library suffix, $(3) variant flags
define VARIANT
build/libmanr$(2).a: $(call objs,$(1),$(LIBRARY_SRC))
	$(AR) $(ARFLAGS) $$@ $$^

build/obj/$(1)/%.o: %.cpp
	@mkdir -p $$(dir $$@)
	$(CXX) $(CXXFLAGS) $(3) $(GTEST_CPPFLAGS) -c $$< -o $$@

build/obj/$(1)/%.o: %.cc
	@mkdir -p $$(dir $$@)
	$(CXX) $(CXXFLAGS) $(3) $(GTEST_CPPFLAGS) -c $$< -o $$@

-include $(patsubst %.o,%.d,$(call objs,$(1),$(LIBRARY_SRC) $(CORE_TEST_SRC) $(MODULES_TEST_SRC) $(SOLVERS_TEST_SRC) \
                                          $(BENCHMARK_SRC) $(GTEST_SRC)))
endef

# $(1) package, $(2) variant name, $(3) library suffix, $(4) test sources
define TEST_BINARY
build/$(1)_$(2): build/libmanr$(3).a $(call objs,$(2),$(4) $(GTEST_SRC))
	$(CXX) $(CXXFLAGS) -o $$@ $(call objs,$(2),$(4) $(GTEST_SRC)) -Lbuild -lmanr$(3) -lpthread
endef

$(eval $(call VARIANT,release,,$(RELEASE_CXXFLAGS)))
$(eval $(call VARIANT,debug,_debug,$(DEBUG_CXXFLAGS)))
$(eval $(call VARIANT,debug_fast,_debug_fast,$(DEBUG_FAST_CXXFLAGS)))
$(eval $(call TEST_BINARY,core,debug,_debug,$(CORE_TEST_SRC)))
$(eval $(call TEST_BINARY,core,debug_fast,_debug_fast,$(CORE_TEST_SRC)))
$(eval $(call TEST_BINARY,modules,debug,_debug,$(MODULES_TEST_SRC)))
$(eval $(call TEST_BINARY,modules,debug_fast,_debug_fast,$(MODULES_TEST_SRC)))
$(eval $(call TEST_BINARY,solvers,debug,_debug,$(SOLVERS_TEST_SRC)))
$(eval $(call TEST_BINARY,solvers,debug_fast,_debug_fast,$(SOLVERS_TEST_SRC)))

build/benchmark: build/libmanr.a $(call objs,release,$(BENCHMARK_SRC) $(GTEST_SRC))
	$(CXX) $(CXXFLAGS) -o $@ $(call objs,release,$(BENCHMARK_SRC) $(GTEST_SRC)) -Lbuild -lmanr -lpthread
