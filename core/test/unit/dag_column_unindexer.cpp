#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_column_unindexer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetKeyed {
    MOCK_METHOD(const expression*, get_keyed, (), (const));
};
struct MockEraseColumn {
    MOCK_METHOD(void, erase_column, (node_id));
};

// The model is keyed.
struct DagColumnUnindexerTest : public ::testing::Test {
    NiceMock<MockGetKeyed> get_keyed;
    NiceMock<MockEraseColumn> erase_column;
    dag_column_unindexer<NiceMock<MockGetKeyed>, NiceMock<MockEraseColumn>> sut{get_keyed, erase_column};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};

    void SetUp() override { ON_CALL(get_keyed, get_keyed()).WillByDefault(Return(&model)); }
};

}

TEST_F(DagColumnUnindexerTest, EachNodeOfTheKeyedExpressionLosesItsKey) {
    InSequence ordered;
    EXPECT_CALL(erase_column, erase_column(4));
    EXPECT_CALL(erase_column, erase_column(2));
    sut.unindex_columns(model, {4, 2});
}

TEST_F(DagColumnUnindexerTest, AnotherExpressionHasNoKeysToLose) {
    EXPECT_CALL(erase_column, erase_column(_)).Times(0);
    sut.unindex_columns(helper, {4, 2});
}
