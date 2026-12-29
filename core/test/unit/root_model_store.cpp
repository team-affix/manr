#include <gtest/gtest.h>
#include "infrastructure/root_model_store.hpp"

namespace {

struct RootModelStoreTest : public ::testing::Test {
    root_model_store sut;
    expression root{.parameter_count = 1, .roots = {1}, .nodes = {{1, node{.content = node::param{.index = 0}}}}};
};

}

TEST_F(RootModelStoreTest, ANewStoreHoldsAnEmptyExpression) {
    EXPECT_EQ(sut.get_root(), (expression{.parameter_count = 0, .roots = {}, .nodes = {}}));
}

TEST_F(RootModelStoreTest, TheRootSetIsGotBack) {
    sut.set_root(root);
    EXPECT_EQ(sut.get_root(), root);
}

TEST_F(RootModelStoreTest, ANewStoreHoldsANextIdOfZero) {
    EXPECT_EQ(sut.get_root_next_id(), 0u);
}

TEST_F(RootModelStoreTest, TheRootsNextIdSetIsGotBack) {
    sut.set_root_next_id(17);
    EXPECT_EQ(sut.get_root_next_id(), 17u);
}
