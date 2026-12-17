#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_term_writer.hpp"

namespace {

using ::testing::NiceMock;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};

// IDs are handed out from 10 up. `f` takes two bits and `g` none.
struct DagTermWriterTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    dag_term_writer<NiceMock<MockMakeId>> sut{make_id};
    node_id next_id = 10;
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 0, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
    }
    static term param(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    term call(const std::shared_ptr<const function_definition>& definition, std::vector<term> children) {
        return term{.content = term::call{.definition = definition, .children = std::move(children)}};
    }
};

}

TEST_F(DagTermWriterTest, ChildrenAreWrittenBeforeTheirParentEachWithANewId) {
    const std::shared_ptr<expression> written = sut.write_terms(2, {call(f, {param(1), call(g, {})})});
    EXPECT_EQ(written->parameter_count, 2u);
    EXPECT_EQ(written->roots, (std::vector<node_id>{12}));
    EXPECT_EQ(written->nodes.at(10), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(written->nodes.at(12), (node{.content = node::call{.definition = f, .children = {10, 11}}}));
}

TEST_F(DagTermWriterTest, EqualSubtermsWithinATermAreOneNode) {
    const std::shared_ptr<expression> written =
        sut.write_terms(1, {call(f, {call(f, {param(0), param(0)}), call(f, {param(0), param(0)})})});
    EXPECT_EQ(written->nodes.size(), 3u);
    EXPECT_EQ(written->nodes.at(written->roots[0]),
              (node{.content = node::call{.definition = f, .children = {11, 11}}}));
}

TEST_F(DagTermWriterTest, EqualSubtermsAcrossTermsAreOneNode) {
    const std::shared_ptr<expression> written =
        sut.write_terms(1, {call(f, {param(0), call(g, {})}), call(g, {}), call(f, {param(0), call(g, {})})});
    EXPECT_EQ(written->nodes.size(), 3u);
    EXPECT_EQ(written->roots[0], written->roots[2]);
    EXPECT_EQ(written->roots[1], 11u);
}
