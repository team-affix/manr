#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_column_indexer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetKeyed {
    MOCK_METHOD(const expression*, get_keyed, (), (const));
};
struct MockHashColumns {
    MOCK_METHOD(size_t, hash_columns, (node_id, const std::vector<evaluation*>&), (const));
};
struct MockInsertColumn {
    MOCK_METHOD(void, insert_column, (node_id, size_t));
};

// The model is keyed; each node hashes to ten times its ID.
struct DagColumnIndexerTest : public ::testing::Test {
    NiceMock<MockGetKeyed> get_keyed;
    NiceMock<MockHashColumns> hash_columns;
    NiceMock<MockInsertColumn> insert_column;
    dag_column_indexer<NiceMock<MockGetKeyed>, NiceMock<MockHashColumns>, NiceMock<MockInsertColumn>> sut{
        get_keyed, hash_columns, insert_column};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    std::vector<evaluation*> evaluations{&evaluated};

    void SetUp() override {
        ON_CALL(get_keyed, get_keyed()).WillByDefault(Return(&model));
        ON_CALL(hash_columns, hash_columns(_, _)).WillByDefault([](node_id id, const std::vector<evaluation*>&) {
            return static_cast<size_t>(id) * 10;
        });
    }
};

}

TEST_F(DagColumnIndexerTest, EachNodeOfTheKeyedExpressionIsKeyedByItsBitsOverTheEvaluations) {
    InSequence ordered;
    EXPECT_CALL(hash_columns, hash_columns(4, evaluations)).WillOnce(Return(40));
    EXPECT_CALL(insert_column, insert_column(4, 40));
    EXPECT_CALL(hash_columns, hash_columns(2, evaluations)).WillOnce(Return(20));
    EXPECT_CALL(insert_column, insert_column(2, 20));
    sut.index_columns(model, {4, 2}, evaluations);
}

TEST_F(DagColumnIndexerTest, AnotherExpressionIsNotKeyed) {
    EXPECT_CALL(hash_columns, hash_columns(_, _)).Times(0);
    EXPECT_CALL(insert_column, insert_column(_, _)).Times(0);
    sut.index_columns(helper, {4, 2}, evaluations);
}
