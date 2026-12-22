#include <cstddef>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/constructive_model_synthesizer.hpp"
#include "value_objects/evaluation.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;
using reduct_t = std::optional<std::vector<size_t>>;
using columns_t = std::map<node_id, bit_column>;

struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const std::vector<example>&));
};
struct MockCollectCandidates {
    MOCK_METHOD(definitions_t, collect_candidates, (const function_signature&, const std::vector<example>&));
};
struct MockTransposeExamples {
    MOCK_METHOD(example_columns, transpose_examples, (const std::vector<example>&), (const));
};
struct MockFitColumns {
    MOCK_METHOD(std::optional<record>, fit_columns, (const function_definition&, const example_columns&, size_t&));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&));
};
struct MockFindReduct {
    MOCK_METHOD(reduct_t, find_reduct, (const std::vector<const bit_column*>&, const bit_column&, size_t),
                (const));
};
struct MockEvaluateColumns {
    MOCK_METHOD(columns_t, evaluate_columns, (const expression&, const std::vector<bit_column>&), (const));
};
struct MockWriteGraph {
    MOCK_METHOD(std::shared_ptr<expression>, write_graph,
                (size_t, const std::vector<wire_graph_node>&, const std::vector<size_t>&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};

// Two inputs over their four combinations and two outputs: y0 = x0 and x1, y1 = x0. A candidate's size is its node
// count; every candidate fits unless it is `unfit`. A candidate's nodes evaluate to `node_columns`. The wires and
// roots written are kept.
struct ConstructiveModelSynthesizerTest : public ::testing::Test {
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockTransposeExamples> transpose_examples;
    NiceMock<MockFitColumns> fit_columns;
    NiceMock<MockCountSize> count_size;
    NiceMock<MockFindReduct> find_reduct;
    NiceMock<MockEvaluateColumns> evaluate_columns;
    NiceMock<MockWriteGraph> write_graph;
    NiceMock<MockMakeDefinition> make_definition;
    constructive_model_synthesizer<NiceMock<MockDeduplicate>, NiceMock<MockCollectCandidates>,
                                   NiceMock<MockTransposeExamples>, NiceMock<MockFitColumns>,
                                   NiceMock<MockCountSize>, NiceMock<MockFindReduct>, NiceMock<MockEvaluateColumns>,
                                   NiceMock<MockWriteGraph>, NiceMock<MockMakeDefinition>>
        sut{deduplicate, collect_candidates, transpose_examples, fit_columns, count_size,
            find_reduct, evaluate_columns,   write_graph,        make_definition, 3, 8};

    const bit_column x0 = bit_column::pack({false, true, false, true});
    const bit_column x1 = bit_column::pack({false, false, true, true});
    const bit_column both = bit_column::pack({false, false, false, true});
    const std::vector<sample> samples{
        sample{.inputs = {false, false}, .outputs = {false, false}},
        sample{.inputs = {true, false}, .outputs = {false, true}},
        sample{.inputs = {false, true}, .outputs = {false, false}},
        sample{.inputs = {true, true}, .outputs = {true, true}},
    };
    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::set<const function_definition*> unfit;
    columns_t node_columns;
    std::vector<wire_graph_node> written_wires;
    std::vector<size_t> written_roots;

    void SetUp() override {
        ON_CALL(deduplicate, deduplicate(_)).WillByDefault([](const std::vector<example>& rows) { return rows; });
        ON_CALL(count_size, count_size(_)).WillByDefault([](expression& e) { return e.nodes.size(); });
        ON_CALL(fit_columns, fit_columns(_, _, _))
            .WillByDefault([this](const function_definition& fitted, const example_columns&, size_t&) {
                if (unfit.contains(&fitted)) return std::optional<record>();
                return std::optional<record>(record{.outputs = {}, .steps = 0, .evaluations = {}});
            });
        ON_CALL(find_reduct, find_reduct(_, _, _)).WillByDefault(Return(reduct_t()));
        ON_CALL(evaluate_columns, evaluate_columns(_, _)).WillByDefault([this](const expression&,
                                                                                const std::vector<bit_column>&) {
            return node_columns;
        });
        ON_CALL(write_graph, write_graph(_, _, _))
            .WillByDefault([this](size_t parameter_count, const std::vector<wire_graph_node>& wires,
                                  const std::vector<size_t>& roots) {
                written_wires = wires;
                written_roots = roots;
                return std::make_shared<expression>(
                    expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
            });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([](std::string name, std::shared_ptr<expression> e) {
                return std::make_shared<const function_definition>(function_definition{
                    .name = name, .parameter_count = e->parameter_count, .callable = {}, .expression = e});
            });
    }
    // A candidate of the given params whose root reads param `index`.
    static std::shared_ptr<const function_definition> make_reader(size_t parameter_count, size_t index) {
        return std::make_shared<const function_definition>(function_definition{
            .name = "reader",
            .parameter_count = parameter_count,
            .callable = {},
            .expression = std::make_shared<expression>(expression{
                .parameter_count = parameter_count, .roots = {0}, .nodes = {{0, node{.content = node::param{
                                                                                       .index = index}}}}})});
    }
    // A candidate of two params: `and` of them, its root node 2.
    std::shared_ptr<const function_definition> make_and() const {
        return std::make_shared<const function_definition>(function_definition{
            .name = "candidate",
            .parameter_count = 2,
            .callable = {},
            .expression = std::make_shared<expression>(expression{
                .parameter_count = 2,
                .roots = {2},
                .nodes = {{0, node{.content = node::param{.index = 0}}},
                          {1, node{.content = node::param{.index = 1}}},
                          {2, node{.content = node::call{.definition = and_definition, .children = {0, 1}}}}}})});
    }
};

}

TEST_F(ConstructiveModelSynthesizerTest, BuildsTheOutputWithTheSmallestReductFirst) {
    ON_CALL(find_reduct, find_reduct(_, Eq(x0), 1)).WillByDefault(Return(reduct_t(std::vector<size_t>{0})));
    ON_CALL(find_reduct, find_reduct(_, Eq(both), 2)).WillByDefault(Return(reduct_t(std::vector<size_t>{0, 1})));
    node_columns = {{0, x0}, {1, x1}, {2, both}};
    {
        InSequence order;
        EXPECT_CALL(collect_candidates, collect_candidates(Eq(function_signature{.parameter_count = 1}), _))
            .WillOnce(Return(definitions_t{make_reader(1, 0)}));
        EXPECT_CALL(collect_candidates, collect_candidates(Eq(function_signature{.parameter_count = 2}), _))
            .WillOnce(Return(definitions_t{make_and()}));
    }
    ASSERT_NE(sut.synthesize_model(samples, 100), nullptr);
    // Wires: x0, x1, and(x0, x1); y0 is the `and`, y1 reads x0.
    ASSERT_EQ(written_wires.size(), 3u);
    EXPECT_EQ(written_roots, (std::vector<size_t>{2, 0}));
    const wire_graph_node::call& call = std::get<wire_graph_node::call>(written_wires[2].content);
    EXPECT_EQ(call.definition, and_definition);
    EXPECT_EQ(call.children, (std::vector<size_t>{0, 1}));
}

TEST_F(ConstructiveModelSynthesizerTest, BuildsTheFirstOutputLeftFromEveryInputWhenNoneHasASmallEnoughReduct) {
    node_columns = {{0, x0}, {1, x1}, {2, both}};
    EXPECT_CALL(find_reduct, find_reduct(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(find_reduct, find_reduct(_, _, 4)).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(Eq(function_signature{.parameter_count = 2}), _))
        .WillOnce(Return(definitions_t{make_and()}))
        .WillOnce(Return(definitions_t{make_reader(2, 0)}));
    ASSERT_NE(sut.synthesize_model(samples, 100), nullptr);
    EXPECT_EQ(written_roots, (std::vector<size_t>{2, 0}));
}

TEST_F(ConstructiveModelSynthesizerTest, MakesANodeGivingTheBitsOfAnEarlierWireThatWire) {
    // y1 is built (from every input) as `and` too, but its bits are x0's on the rows: so its root is x0's wire.
    node_columns = {{0, x0}, {1, x1}, {2, both}};
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(definitions_t{make_and()}));
    std::vector<columns_t> evaluated{{{0, x0}, {1, x1}, {2, both}}, {{0, x0}, {1, x1}, {2, x0}}};
    size_t call = 0;
    ON_CALL(evaluate_columns, evaluate_columns(_, _)).WillByDefault([&](const expression&,
                                                                        const std::vector<bit_column>&) {
        return evaluated[call++];
    });
    ASSERT_NE(sut.synthesize_model(samples, 100), nullptr);
    EXPECT_EQ(written_wires.size(), 3u);
    EXPECT_EQ(written_roots, (std::vector<size_t>{2, 0}));
}

TEST_F(ConstructiveModelSynthesizerTest, TakesTheSmallestCandidateThatFits) {
    const std::shared_ptr<const function_definition> smallest = make_reader(2, 0);
    const std::shared_ptr<const function_definition> larger = make_and();
    const std::shared_ptr<const function_definition> unfitting = make_reader(2, 1);
    unfit.insert(unfitting.get());
    node_columns = {{0, x0}, {1, x1}, {2, both}};
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(definitions_t{unfitting, larger, smallest}));
    ASSERT_NE(sut.synthesize_model(samples, 100), nullptr);
    EXPECT_EQ(written_roots, (std::vector<size_t>{0, 0}));
}

TEST_F(ConstructiveModelSynthesizerTest, GivesNullWhenNoCandidateFitsAnOutput) {
    const std::shared_ptr<const function_definition> unfitting = make_and();
    unfit.insert(unfitting.get());
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(definitions_t{unfitting}));
    EXPECT_CALL(write_graph, write_graph(_, _, _)).Times(0);
    EXPECT_EQ(sut.synthesize_model(samples, 100), nullptr);
}

TEST_F(ConstructiveModelSynthesizerTest, FindsReductsAmongTheNewestBuiltWiresFirstThenTheInputs) {
    // y0 is built first, as `and`; y1's search then sees the pool [and(x0, x1), x0, x1].
    ON_CALL(find_reduct, find_reduct(_, Eq(both), 2)).WillByDefault(Return(reduct_t(std::vector<size_t>{0, 1})));
    node_columns = {{0, x0}, {1, x1}, {2, both}};
    ON_CALL(collect_candidates, collect_candidates(Eq(function_signature{.parameter_count = 2}), _))
        .WillByDefault(Return(definitions_t{make_and()}));
    ON_CALL(collect_candidates, collect_candidates(Eq(function_signature{.parameter_count = 1}), _))
        .WillByDefault(Return(definitions_t{make_reader(1, 0)}));
    std::vector<std::vector<bit_column>> pools;
    ON_CALL(find_reduct, find_reduct(_, Eq(x0), _))
        .WillByDefault([&](const std::vector<const bit_column*>& pool, const bit_column&, size_t size) {
            std::vector<bit_column> seen;
            for (const bit_column* const column : pool)
                seen.push_back(*column);
            pools.push_back(seen);
            return size == 1 && pools.size() > 3 ? reduct_t(std::vector<size_t>{1}) : reduct_t();
        });
    ASSERT_NE(sut.synthesize_model(samples, 100), nullptr);
    ASSERT_FALSE(pools.empty());
    EXPECT_EQ(pools.back(), (std::vector<bit_column>{both, x0, x1}));
    EXPECT_EQ(written_roots, (std::vector<size_t>{2, 0}));
}
