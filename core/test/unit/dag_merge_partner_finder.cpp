#include <memory>
#include <unordered_set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_merge_partner_finder.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockGetKeyed {
    MOCK_METHOD(const expression*, get_keyed, (), (const));
};
struct MockHashColumns {
    MOCK_METHOD(size_t, hash_columns, (node_id, const std::vector<evaluation*>&), (const));
};
struct MockGetNodes {
    MOCK_METHOD(const std::unordered_set<node_id>&, get_nodes, (size_t), (const));
};

// An expression of nodes 1 to 5 over two evaluations: 1, 3 and 5 give 01 then 1; 2 gives 01 then 0; 4 gives 10 then
// 1. The model is keyed, and node 1 hashes to 7, under which the store keys 1, 2 and 5 (2 a collision).
struct DagMergePartnerFinderTest : public ::testing::Test {
    NiceMock<MockGetKeyed> get_keyed;
    NiceMock<MockHashColumns> hash_columns;
    NiceMock<MockGetNodes> get_nodes;
    dag_merge_partner_finder<NiceMock<MockGetKeyed>, NiceMock<MockHashColumns>, NiceMock<MockGetNodes>> sut{
        get_keyed, hash_columns, get_nodes};
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 0, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    std::vector<evaluation*> evaluations{&first, &second};
    std::unordered_set<node_id> keyed{1, 2, 5};

    void add_node(node_id id, std::vector<bool> first_bits, std::vector<bool> second_bits) {
        model.nodes.emplace(id, node{.content = node::param{.index = id}});
        helper.nodes.emplace(id, node{.content = node::param{.index = id}});
        first.records.emplace(id, record{.outputs = bit_column::pack(first_bits), .steps = 0, .evaluations = {}});
        second.records.emplace(id, record{.outputs = bit_column::pack(second_bits), .steps = 0, .evaluations = {}});
    }
    void SetUp() override {
        add_node(1, {false, true}, {true});
        add_node(2, {false, true}, {false});
        add_node(3, {false, true}, {true});
        add_node(4, {true, false}, {true});
        add_node(5, {false, true}, {true});
        ON_CALL(get_keyed, get_keyed()).WillByDefault(Return(&model));
        ON_CALL(hash_columns, hash_columns(1, _)).WillByDefault(Return(7));
        ON_CALL(get_nodes, get_nodes(7)).WillByDefault(ReturnRef(keyed));
    }
};

}

TEST_F(DagMergePartnerFinderTest, InTheKeyedExpressionThePartnersAreTheNodesKeyedAlikeWhoseBitsAgreeEverywhere) {
    EXPECT_CALL(hash_columns, hash_columns(1, evaluations)).WillOnce(Return(7));
    EXPECT_EQ(sut.find_partners(model, 1, evaluations), (std::vector<node_id>{5}));
}

TEST_F(DagMergePartnerFinderTest, InAnotherExpressionEveryNodeIsLookedAtAndNoneIsHashed) {
    EXPECT_CALL(hash_columns, hash_columns(_, _)).Times(0);
    EXPECT_EQ(sut.find_partners(helper, 1, evaluations), (std::vector<node_id>{3, 5}));
}

TEST_F(DagMergePartnerFinderTest, ANodeWithNoEqualHasNoPartner) {
    EXPECT_TRUE(sut.find_partners(helper, 4, evaluations).empty());
}
