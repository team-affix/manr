#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_input_finder.hpp"
#include "infrastructure/node_position_pool.hpp"

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

struct MockGetBodyRoot {
    MOCK_METHOD(const node*, get, (context_id), (const));
};

struct MockMakeNodePosition {
    MOCK_METHOD(std::shared_ptr<const node_position>, make_node_position,
                (const std::shared_ptr<const node_position>&, size_t));
};

struct MockLocateNode {
    MOCK_METHOD(const node*, locate, (const node*, const std::shared_ptr<const node_position>&), (const));
};

// The body: add(add(x, y), add(x, 4)). Positions: {0} is add(x, y), {0, 0} and {1, 0} are both x, {0, 1} is y,
// {1} is add(x, 4), {1, 1} is 4.
using positions_t = std::vector<std::shared_ptr<const node_position>>;

struct CutInputFinderTest : public ::testing::Test {
    node_position_pool positions;
    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }
    NiceMock<MockGetBodyRoot> get_body_root;
    NiceMock<MockLocateNode> locate_node;
    NiceMock<MockMakeNodePosition> make_node_position;
    cut_input_finder<MockGetBodyRoot, MockLocateNode, MockMakeNodePosition> sut{get_body_root, locate_node,
                                                                              make_node_position};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition body{
        .name = "model",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = context_id{2},
    };

    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
    node literal{.content = node::call{.definition = &four, .children = {}}};
    node x_plus_y{.content = node::call{.definition = &add, .children = {&x, &y}}};
    node x_plus_4{.content = node::call{.definition = &add, .children = {&x, &literal}}};
    node root{.content = node::call{.definition = &add, .children = {&x_plus_y, &x_plus_4}}};

    void SetUp() override {
        ON_CALL(get_body_root, get(2)).WillByDefault(Return(&root));
        // The positions are built with a real pool, as inputs; the finder only ever sees these stubs.
        const std::vector<std::vector<size_t>> children{{0}, {1}, {0, 0}, {0, 1}, {1, 0}, {1, 1}};
        for (const std::vector<size_t>& steps : children) {
            const std::shared_ptr<const node_position> parent =
                at(std::vector<size_t>(steps.begin(), steps.end() - 1));
            ON_CALL(make_node_position, make_node_position(parent, steps.back())).WillByDefault(Return(at(steps)));
        }
    }

    cut_inputs find(std::shared_ptr<const node_position> at, const node* found, positions_t frontier) {
        ON_CALL(locate_node, locate(&root, at)).WillByDefault(Return(found));
        return sut.find_inputs(cut{.body = &body, .root = at, .frontier = frontier});
    }

};

}

TEST_F(CutInputFinderTest, TheWalkStartsAtTheNodeLocatedAtTheRootInTheBodysSyntax) {
    const std::shared_ptr<const node_position> cut_root = at({0});
    EXPECT_CALL(get_body_root, get(2)).WillOnce(Return(&root));
    EXPECT_CALL(locate_node, locate(&root, cut_root)).WillOnce(Return(&x_plus_y));
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .root = cut_root, .frontier = {at({0, 1})}});
    EXPECT_EQ(found.edges, (positions_t{at({0, 1})}));
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ACutWholeDownToTheLeavesReadsOnlyTheArguments) {
    const cut_inputs found = find(at({}), &root, {});
    EXPECT_TRUE(found.edges.empty());
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ACutWhoseEdgesAreAllSeveredReadsNoArguments) {
    const cut_inputs found = find(at({}), &root, {at({0}), at({1})});
    EXPECT_EQ(found.edges, (positions_t{at({0}), at({1})}));
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, AMixedCutReadsItsEdgesAndTheArguments) {
    const cut_inputs found = find(at({}), &root, {at({0})});
    EXPECT_EQ(found.edges, (positions_t{at({0})}));
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ALoneConstantIsALeafAndReadsTheArguments) {
    const cut_inputs found = find(at({1, 1}), &literal, {});
    EXPECT_TRUE(found.edges.empty());
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ALoneParamIsALeafAndReadsTheArguments) {
    const cut_inputs found = find(at({0, 1}), &y, {});
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, SeveringTheEdgeToAParamMakesItAnExplicitInput) {
    const cut_inputs found = find(at({0}), &x_plus_y, {at({0, 0}), at({0, 1})});
    EXPECT_EQ(found.edges, (positions_t{at({0, 0}), at({0, 1})}));
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, EdgesAreOrderedLeftToRightNotByFrontierOrder) {
    const cut_inputs found = find(at({}), &root, {at({1, 1}), at({0, 1}), at({1, 0}), at({0, 0})});
    EXPECT_EQ(found.edges, (positions_t{at({0, 0}), at({0, 1}), at({1, 0}), at({1, 1})}));
}

TEST_F(CutInputFinderTest, TwoOccurrencesOfOneNodeAreTwoInputs) {
    const cut_inputs found = find(at({}), &root, {at({0, 0}), at({1, 0}), at({0, 1}), at({1, 1})});
    EXPECT_EQ(found.edges.size(), 4u);
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, SeveringOneOccurrenceOfANodeLeavesTheOtherInside) {
    const cut_inputs found = find(at({}), &root, {at({0, 0}), at({0, 1}), at({1, 1})});
    EXPECT_EQ(found.edges, (positions_t{at({0, 0}), at({0, 1}), at({1, 1})}));
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ACallToABodyWithChildrenIsWalkedThroughItsArgumentsOnly) {
    function_definition helper{
        .name = "helper",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = context_id{3},
    };
    const node call{.content = node::call{.definition = &helper, .children = {&x_plus_y}}};
    const cut_inputs found = find(at({}), &call, {at({0})});
    EXPECT_EQ(found.edges, (positions_t{at({0})}));
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ARootOnItsOwnFrontierThrowsInDebug) {
    EXPECT_THROW(find(at({0}), &x_plus_y, {at({0})}), std::logic_error);
}

TEST_F(CutInputFinderTest, AFrontierPositionOutsideTheRootThrowsInDebug) {
    EXPECT_THROW(find(at({0}), &x_plus_y, {at({0, 0}), at({0, 1}), at({1, 1})}), std::logic_error);
}

TEST_F(CutInputFinderTest, AFrontierPositionUnderAnotherThrowsInDebug) {
    EXPECT_THROW(find(at({}), &root, {at({0}), at({0, 0})}), std::logic_error);
}

TEST_F(CutInputFinderTest, AFrontierPositionListedTwiceThrowsInDebug) {
    EXPECT_THROW(find(at({}), &root, {at({0}), at({0})}), std::logic_error);
}

TEST_F(CutInputFinderTest, EachChildTheWalkEntersIsNamedByTheInjectedMaker) {
    EXPECT_CALL(make_node_position, make_node_position(_, _)).Times(AnyNumber());
    EXPECT_CALL(make_node_position, make_node_position(at({0}), 0)).Times(1);
    EXPECT_CALL(make_node_position, make_node_position(at({0}), 1)).Times(1);
    find(at({0}), &x_plus_y, {});
}

TEST_F(CutInputFinderTest, AFrontierPositionsChildrenAreNeverNamed) {
    EXPECT_CALL(make_node_position, make_node_position(_, _)).Times(AnyNumber());
    EXPECT_CALL(make_node_position, make_node_position(at({0}), _)).Times(0);
    find(at({}), &root, {at({0})});
}
