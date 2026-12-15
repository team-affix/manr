#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/term_reader.hpp"
#include "value_objects/node.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::StrictMock;

struct MockReadSubtree {
    MOCK_METHOD(term, read_subtree, (const expression&, node_id), (const));
};

// Each subtree read is told apart by the param index it is read as.
struct TermReaderTest : public ::testing::Test {
    NiceMock<MockReadSubtree> read_subtree;
    term_reader<NiceMock<MockReadSubtree>> sut{read_subtree};

    expression read{.parameter_count = 2,
                    .roots = {3, 1},
                    .nodes = {{1, node{.content = node::param{.index = 0}}},
                              {3, node{.content = node::param{.index = 1}}}}};

    static term marked(size_t mark) {
        return term{.content = term::param{.index = mark}};
    }
};

}

TEST_F(TermReaderTest, EachRootIsReadAsItsSubtreeInRootOrder) {
    InSequence in_order;
    EXPECT_CALL(read_subtree, read_subtree(Ref(read), 3)).WillOnce(Return(marked(30)));
    EXPECT_CALL(read_subtree, read_subtree(Ref(read), 1)).WillOnce(Return(marked(10)));
    const std::vector<term> terms = sut.read_terms(read);
    ASSERT_EQ(terms.size(), 2u);
    EXPECT_EQ(std::get<term::param>(terms[0].content).index, 30u);
    EXPECT_EQ(std::get<term::param>(terms[1].content).index, 10u);
}

TEST_F(TermReaderTest, OnlyTheRootsAreRead) {
    StrictMock<MockReadSubtree> strict;
    term_reader<StrictMock<MockReadSubtree>> reader{strict};
    read.roots = {1};
    EXPECT_CALL(strict, read_subtree(Ref(read), 1)).WillOnce(Return(marked(10)));
    EXPECT_EQ(reader.read_terms(read).size(), 1u);
}

TEST_F(TermReaderTest, AnExpressionWithNoRootsIsReadAsNoTerms) {
    read.roots.clear();
    EXPECT_CALL(read_subtree, read_subtree(_, _)).Times(0);
    EXPECT_TRUE(sut.read_terms(read).empty());
}
