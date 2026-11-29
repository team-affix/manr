#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/list_element_finder.hpp"
#include "value_objects/list_symbols.hpp"

namespace {

struct ListElementFinderTest : ::testing::Test {
    expr_pool pool{};
    list_symbols symbols{.nil = 1, .cons = 2, .append = 3, .reverse = 4, .map = 5, .filter = 6, .fold = 7,
                         .lambda = 8, .input = 9, .element = 9, .head = 9, .accumulator = 10};
    list_element_finder finder{symbols};
    const expr* nil = pool.make_functor(1, {});
    const expr* one = pool.make_functor(100, {});
    const expr* two = pool.make_functor(101, {});
};

}

TEST_F(ListElementFinderTest, TheElementsOfAListAreReadInOrder) {
    const expr* list = pool.make_functor(2, {one, pool.make_functor(2, {two, pool.make_functor(2, {one, nil})})});
    EXPECT_EQ(finder.find_elements(list), std::optional<std::vector<const expr*>>({one, two, one}));
}

TEST_F(ListElementFinderTest, TheEmptyListHasNoElements) {
    EXPECT_EQ(finder.find_elements(nil), std::optional<std::vector<const expr*>>(std::vector<const expr*>{}));
}

TEST_F(ListElementFinderTest, AChainNotEndingInNilIsNotAList) {
    EXPECT_EQ(finder.find_elements(pool.make_functor(2, {one, two})), std::nullopt);
}

TEST_F(ListElementFinderTest, AChainEndingInAHoleIsNotAList) {
    EXPECT_EQ(finder.find_elements(pool.make_functor(2, {one, pool.make_var(0)})), std::nullopt);
}
