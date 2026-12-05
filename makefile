# ==============================================================================
# Toolchain
# ==============================================================================

MAKEFLAGS += -j$(shell nproc)

CXX      = g++
DEPFLAGS = -MMD -MP
AR       = ar
ARFLAGS  = rcs

CXXFLAGS = -std=c++20 -Wall -Wextra -I. -Icore/hpp \
           -Imultiprecision/include -Iboost_config/include $(DEPFLAGS)

DEBUG_CXXFLAGS      = -DDEBUG -g
DEBUG_FAST_CXXFLAGS = -DDEBUG -g -O3
RELEASE_CXXFLAGS    = -O3

GTEST_CPPFLAGS = \
    -Igoogletest/googletest/include -Igoogletest/googlemock/include \
    -Igoogletest/googletest -Igoogletest/googlemock
GTEST_SRC = googletest/googletest/src/gtest-all.cc googletest/googlemock/src/gmock-all.cc

# ==============================================================================
# Sources  (discovered, so a new file never needs registering here)
# ==============================================================================

CORE_SRC      = $(shell find core/cpp -name '*.cpp' 2>/dev/null | sort)
CORE_TEST_SRC = $(shell find core/test -name '*.cpp' | sort)

# $(call objs,<variant>,<sources>) -> build/obj/<variant>/<source path>.o
objs = $(patsubst %,build/obj/$(1)/%.o,$(basename $(2)))

# ==============================================================================
# Targets
# ==============================================================================

.PHONY: all core core_debug core_debug_fast run_tests run_valgrind clean

all: core core_debug_fast

core: build/libmanr_core.a

core_debug:      build/core_debug
core_debug_fast: build/core_debug_fast

run_tests: core_debug_fast
	./build/core_debug_fast

# Memory check: any lost block or memory error fails the run. Still-reachable blocks are Google Mock's own statics.
run_valgrind: core_debug
	valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect,possible --error-exitcode=1 \
	    ./build/core_debug

clean:
	rm -rf build

# ==============================================================================
# Library and test binary, per variant
# ==============================================================================

# $(1) variant name, $(2) library suffix, $(3) variant flags
define VARIANT
build/libmanr_core$(2).a: $(call objs,$(1),$(CORE_SRC))
	$(AR) $(ARFLAGS) $$@ $$^

build/obj/$(1)/%.o: %.cpp
	@mkdir -p $$(dir $$@)
	$(CXX) $(CXXFLAGS) $(3) -c $$< -o $$@

build/obj/$(1)/%.o: %.cc
	@mkdir -p $$(dir $$@)
	$(CXX) $(CXXFLAGS) $(3) $(GTEST_CPPFLAGS) -c $$< -o $$@

build/obj/$(1)/core/test/%.o: core/test/%.cpp
	@mkdir -p $$(dir $$@)
	$(CXX) $(CXXFLAGS) $(3) $(GTEST_CPPFLAGS) -c $$< -o $$@

-include $(patsubst %.o,%.d,$(call objs,$(1),$(CORE_SRC) $(CORE_TEST_SRC) $(GTEST_SRC)))
endef

# $(1) variant name, $(2) library suffix
define TEST_BINARY
build/core_$(1): build/libmanr_core$(2).a $(call objs,$(1),$(CORE_TEST_SRC) $(GTEST_SRC))
	$(CXX) $(CXXFLAGS) -o $$@ $(call objs,$(1),$(CORE_TEST_SRC) $(GTEST_SRC)) \
	    -Lbuild -lmanr_core$(2) -lpthread
endef

$(eval $(call VARIANT,release,,$(RELEASE_CXXFLAGS)))
$(eval $(call VARIANT,debug,_debug,$(DEBUG_CXXFLAGS)))
$(eval $(call VARIANT,debug_fast,_debug_fast,$(DEBUG_FAST_CXXFLAGS)))
$(eval $(call TEST_BINARY,debug,_debug))
$(eval $(call TEST_BINARY,debug_fast,_debug_fast))
