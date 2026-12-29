#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/id_maker.hpp"

namespace {

using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetNextId {
    MOCK_METHOD(node_id, get_next_id, (), (const));
};
struct MockSetNextId {
    MOCK_METHOD(void, set_next_id, (node_id));
};

// The next ID kept is 7.
struct IdMakerTest : public ::testing::Test {
    NiceMock<MockGetNextId> get_next_id;
    NiceMock<MockSetNextId> set_next_id;
    id_maker<NiceMock<MockGetNextId>, NiceMock<MockSetNextId>> sut{get_next_id, set_next_id};

    void SetUp() override {
        ON_CALL(get_next_id, get_next_id()).WillByDefault(Return(7));
    }
};

}

TEST_F(IdMakerTest, TheIdMadeIsTheNextIdKept) {
    EXPECT_EQ(sut.make_id(), 7u);
}

TEST_F(IdMakerTest, TheNextIdIsReadThenSetToOneMore) {
    InSequence order;
    EXPECT_CALL(get_next_id, get_next_id()).WillOnce(Return(7));
    EXPECT_CALL(set_next_id, set_next_id(8));
    sut.make_id();
}

TEST_F(IdMakerTest, EachIdIsReadAfresh) {
    EXPECT_CALL(get_next_id, get_next_id()).WillOnce(Return(7)).WillOnce(Return(2));
    EXPECT_EQ(sut.make_id(), 7u);
    EXPECT_EQ(sut.make_id(), 2u);
}
