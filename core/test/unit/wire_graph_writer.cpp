#include <memory>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wire_graph_writer.hpp"

namespace {

using ::testing::NiceMock;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};

// IDs are handed out 10, 11, 12, ... in order.
struct WireGraphWriterTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    wire_graph_writer<NiceMock<MockMakeId>> sut{make_id};
    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    node_id next_id = 10;

    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
    }
    static wire_graph_node make_param(size_t index) {
        return wire_graph_node{.content = wire_graph_node::param{.index = index}};
    }
    wire_graph_node make_and(size_t first, size_t second) const {
        return wire_graph_node{
            .content = wire_graph_node::call{.definition = and_definition, .children = {first, second}}};
    }
    static const node::call& read_call(const expression& e, node_id id) {
        return std::get<node::call>(e.nodes.at(id).content);
    }
};

}

TEST_F(WireGraphWriterTest, WritesAWireThatSeveralCallsReadAsOneNodeTheyShare) {
    // 0, 1: params; 2 = and(0, 1); 3 = and(2, 0); 4 = and(2, 1).
    const std::vector<wire_graph_node> wires{make_param(0), make_param(1), make_and(0, 1), make_and(2, 0),
                                             make_and(2, 1)};
    const std::shared_ptr<expression> written = sut.write_graph(2, wires, {3, 4});
    EXPECT_EQ(written->nodes.size(), 5u);
    const node::call& first = read_call(*written, written->roots[0]);
    const node::call& second = read_call(*written, written->roots[1]);
    EXPECT_EQ(first.children[0], second.children[0]);
    EXPECT_EQ(first.children[1], read_call(*written, first.children[0]).children[0]);
}

TEST_F(WireGraphWriterTest, LeavesOutWiresNoRootReaches) {
    const std::vector<wire_graph_node> wires{make_param(0), make_param(1), make_param(2), make_and(0, 1)};
    const std::shared_ptr<expression> written = sut.write_graph(3, wires, {3});
    EXPECT_EQ(written->nodes.size(), 3u);
    EXPECT_EQ(written->parameter_count, 3u);
}

TEST_F(WireGraphWriterTest, WritesARootThatIsAParamAndRootsThatShareAWire) {
    const std::vector<wire_graph_node> wires{make_param(0), make_param(1), make_and(1, 0)};
    const std::shared_ptr<expression> written = sut.write_graph(2, wires, {0, 2, 2});
    ASSERT_EQ(written->roots.size(), 3u);
    EXPECT_EQ(std::get<node::param>(written->nodes.at(written->roots[0]).content).index, 0u);
    EXPECT_EQ(written->roots[1], written->roots[2]);
    const node::call& call = read_call(*written, written->roots[1]);
    EXPECT_EQ(call.definition, and_definition);
    EXPECT_EQ(std::get<node::param>(written->nodes.at(call.children[0]).content).index, 1u);
    EXPECT_EQ(call.children[1], written->roots[0]);
}

TEST_F(WireGraphWriterTest, GivesEveryNodeAFreshId) {
    const std::vector<wire_graph_node> wires{make_param(0), make_param(1), make_and(0, 1)};
    const std::shared_ptr<expression> written = sut.write_graph(2, wires, {2});
    std::vector<node_id> ids;
    for (const auto& [id, held] : written->nodes)
        ids.push_back(id);
    EXPECT_EQ(ids, (std::vector<node_id>{10, 11, 12}));
}
