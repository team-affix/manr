#include <memory>
#include <optional>
#include <stdexcept>
#include <typeindex>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/body.hpp"

namespace {

struct BodyTest : public ::testing::Test {
    type int_type{.content = std::type_index(typeid(int))};
    std::shared_ptr<const function_definition> add =
        std::make_shared<const function_definition>(function_definition{.name = "add", .function_type = nullptr,
                                                                        .callable = {}});
    body sut{{&int_type, &int_type}};

    node param(size_t index) const { return node{.content = node::param{.index = index}}; }
    node call(std::vector<node_id> children) const {
        return node{.content = node::call{.definition = add, .children = std::move(children)}};
    }
    std::vector<node_id> children(node_id id) const { return std::get<node::call>(sut.get_node(id).content).children; }
};

}

TEST_F(BodyTest, ItHoldsItsParameterTypes) {
    EXPECT_EQ(sut.get_parameter_types(), (std::vector<const type*>{&int_type, &int_type}));
}

TEST_F(BodyTest, AnInsertedNodeIsFoundUnderItsId) {
    sut.insert_node(7, param(1));
    EXPECT_EQ(sut.get_node(7), param(1));
    EXPECT_EQ(sut.get_nodes().size(), 1u);
}

TEST_F(BodyTest, InsertingAnIdTwiceThrowsInDebug) {
    sut.insert_node(7, param(1));
    EXPECT_THROW(sut.insert_node(7, param(0)), std::logic_error);
}

TEST_F(BodyTest, TheRootIsTheNodeSet) {
    sut.insert_node(1, param(0));
    sut.set_root(1);
    EXPECT_EQ(sut.get_root(), 1u);
}

TEST_F(BodyTest, ABodyWithNoRootSetHasNone) {
    EXPECT_THROW(sut.get_root(), std::bad_optional_access);
}

TEST_F(BodyTest, SettingAMissingRootThrowsInDebug) {
    EXPECT_THROW(sut.set_root(1), std::logic_error);
}

TEST_F(BodyTest, ReplacingTheRootMakesTheReplacementTheRoot) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, param(1));
    sut.set_root(1);
    sut.replace_node(1, 2);
    EXPECT_EQ(sut.get_root(), 2u);
}

TEST_F(BodyTest, ReplacingAChildPutsTheReplacementInItsSlot) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, param(1));
    sut.insert_node(3, call({1, 2}));
    sut.set_root(3);
    sut.insert_node(4, param(1));
    sut.replace_node(1, 4);
    EXPECT_EQ(children(3), (std::vector<node_id>{4, 2}));
}

TEST_F(BodyTest, AReplacementCanBeReplacedInTurn) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, call({1}));
    sut.set_root(2);
    sut.insert_node(3, param(1));
    sut.replace_node(1, 3);
    sut.insert_node(4, param(0));
    sut.replace_node(3, 4);
    EXPECT_EQ(children(2), (std::vector<node_id>{4}));
}

TEST_F(BodyTest, AReplacedNodeHasNoSlotAnyMore) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, call({1}));
    sut.set_root(2);
    sut.insert_node(3, param(1));
    sut.replace_node(1, 3);
    EXPECT_THROW(sut.replace_node(1, 3), std::logic_error);
}

TEST_F(BodyTest, AChildCanTakeItsParentsSlot) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, call({1}));
    sut.insert_node(3, call({2}));
    sut.set_root(3);
    sut.replace_node(2, 1);
    sut.erase_node(2);
    EXPECT_EQ(children(3), (std::vector<node_id>{1}));
    sut.insert_node(4, param(1));
    sut.replace_node(1, 4);
    EXPECT_EQ(children(3), (std::vector<node_id>{4}));
}

TEST_F(BodyTest, ANodeInsertedOverChildrenBecomesTheirParent) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, call({1}));
    sut.set_root(2);
    sut.insert_node(3, call({1}));
    sut.replace_node(2, 3);
    sut.erase_node(2);
    sut.insert_node(4, param(1));
    sut.replace_node(1, 4);
    EXPECT_EQ(sut.get_root(), 3u);
    EXPECT_EQ(children(3), (std::vector<node_id>{4}));
}

TEST_F(BodyTest, AnErasedNodeIsGone) {
    sut.insert_node(1, param(0));
    sut.erase_node(1);
    EXPECT_TRUE(sut.get_nodes().empty());
    EXPECT_THROW(sut.get_node(1), std::out_of_range);
}

TEST_F(BodyTest, ErasingAMissingNodeThrowsInDebug) {
    EXPECT_THROW(sut.erase_node(1), std::logic_error);
}

TEST_F(BodyTest, ErasingAParentLeavesItsChildrenWithoutASlot) {
    sut.insert_node(1, param(0));
    sut.insert_node(2, call({1}));
    sut.insert_node(3, param(1));
    sut.set_root(3);
    sut.erase_node(2);
    EXPECT_THROW(sut.replace_node(1, 3), std::logic_error);
}
