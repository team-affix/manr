#include <any>
#include <memory>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_solver.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const function_signature&, const std::vector<example>&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(std::vector<std::shared_ptr<const function_definition>>, collect_candidates,
                (const function_signature&, const std::vector<example>&), (const));
};
struct MockTraceModel {
    MOCK_METHOD(bool, trace_model, (const function_definition&, const std::vector<example>&, size_t));
};
struct MockReduce {
    MOCK_METHOD(size_t, reduce, (expression&));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&), (const));
};

// Three examples, the first two the same; the deduplicator keeps the first and the last. The synthesizers propose
// `table` alone unless a test says so (size 9, 5 once reduced); `smaller` has size 2, and tracing succeeds.
struct ModelSolverTest : public ::testing::Test {
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockTraceModel> trace_model;
    NiceMock<MockReduce> reduce;
    NiceMock<MockCountSize> count_size;
    model_solver<NiceMock<MockDeduplicate>, NiceMock<MockCollectCandidates>, NiceMock<MockTraceModel>,
                 NiceMock<MockReduce>, NiceMock<MockCountSize>>
        sut{deduplicate, collect_candidates, trace_model, reduce, count_size};

    type int_type{.content = std::type_index(typeid(int))};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = std::any(10)},
                                  example{.inputs = {std::any(1)}, .output = std::any(10)},
                                  example{.inputs = {std::any(2)}, .output = std::any(20)}};
    std::shared_ptr<expression> table_expression = std::make_shared<expression>(
        expression{.parameter_types = {&int_type}, .root = 1, .nodes = {}});
    std::shared_ptr<const function_definition> table = std::make_shared<const function_definition>(
        function_definition{.name = "table", .function_type = nullptr, .callable = {}, .expression = table_expression});
    std::shared_ptr<expression> smaller_expression = std::make_shared<expression>(
        expression{.parameter_types = {&int_type}, .root = 2, .nodes = {}});
    std::shared_ptr<const function_definition> smaller = std::make_shared<const function_definition>(
        function_definition{.name = "smaller", .function_type = nullptr, .callable = {},
                            .expression = smaller_expression});
    using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

    void SetUp() override {
        ON_CALL(deduplicate, deduplicate(_, _))
            .WillByDefault([](const function_signature&, const std::vector<example>& rows) {
                return std::vector<example>{rows.front(), rows.back()};
            });
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{table}));
        ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(true));
        ON_CALL(reduce, reduce(_)).WillByDefault(Return(0));
        ON_CALL(count_size, count_size(Ref(*table_expression))).WillByDefault(Return(9));
        ON_CALL(count_size, count_size(Ref(*smaller_expression))).WillByDefault(Return(2));
        EXPECT_CALL(trace_model, trace_model(_, _, _)).Times(AnyNumber());
        EXPECT_CALL(reduce, reduce(_)).Times(AnyNumber());
        EXPECT_CALL(count_size, count_size(_)).Times(AnyNumber());
    }
};

}

TEST_F(ModelSolverTest, TheExamplesAreDeduplicatedUnderTheSignature) {
    EXPECT_CALL(deduplicate, deduplicate(signature, _))
        .WillOnce([](const function_signature&, const std::vector<example>& rows) {
            EXPECT_EQ(rows.size(), 3u);
            return std::vector<example>{rows.front(), rows.back()};
        });
    sut.solve(signature, examples, 50);
}

TEST_F(ModelSolverTest, TheSynthesizersAreAskedOnTheDeduplicatedRows) {
    EXPECT_CALL(collect_candidates, collect_candidates(signature, _))
        .WillOnce([this](const function_signature&, const std::vector<example>& rows) {
            EXPECT_EQ(rows.size(), 2u);
            EXPECT_EQ(std::any_cast<int>(rows[1].inputs[0]), 2);
            return candidates_t{table};
        });
    sut.solve(signature, examples, 50);
}

TEST_F(ModelSolverTest, NoCandidateGivesNoModelAndNothingIsTraced) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{}));
    EXPECT_CALL(trace_model, trace_model(_, _, _)).Times(0);
    EXPECT_CALL(reduce, reduce(_)).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), nullptr);
}

TEST_F(ModelSolverTest, ACandidateIsTracedOnEveryExampleWithTheBudget) {
    EXPECT_CALL(trace_model, trace_model(Ref(*table), _, 50))
        .WillOnce([](const function_definition&, const std::vector<example>& traced, size_t) {
            EXPECT_EQ(traced.size(), 3u);
            return true;
        });
    sut.solve(signature, examples, 50);
}

TEST_F(ModelSolverTest, ACandidateThatFailsToTraceGivesNoModelAndIsNotReduced) {
    ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(false));
    EXPECT_CALL(reduce, reduce(_)).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), nullptr);
}

TEST_F(ModelSolverTest, TheTracedCandidatesExpressionIsReducedAndTheCandidateReturned) {
    InSequence in_order;
    EXPECT_CALL(trace_model, trace_model(_, _, _)).WillOnce(Return(true));
    EXPECT_CALL(reduce, reduce(Ref(*table_expression))).WillOnce(Return(3));
    EXPECT_EQ(sut.solve(signature, examples, 50), table);
}

TEST_F(ModelSolverTest, ALaterCandidateSmallerThanTheReducedOneIsTracedReducedAndReturned) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{table, smaller}));
    EXPECT_CALL(count_size, count_size(Ref(*table_expression))).WillOnce(Return(9)).WillOnce(Return(5));
    EXPECT_CALL(trace_model, trace_model(Ref(*smaller), _, 50)).WillOnce(Return(true));
    EXPECT_CALL(reduce, reduce(Ref(*smaller_expression))).WillOnce(Return(0));
    EXPECT_EQ(sut.solve(signature, examples, 50), smaller);
}

TEST_F(ModelSolverTest, ACandidateNoSmallerThanTheBestReducedOneIsNotTraced) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{smaller, table}));
    EXPECT_CALL(trace_model, trace_model(Ref(*table), _, _)).Times(0);
    EXPECT_CALL(reduce, reduce(Ref(*table_expression))).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), smaller);
}

TEST_F(ModelSolverTest, WhenTheKeptCandidateIsNotTheLastTracedItIsTracedAgain) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{table, smaller}));
    EXPECT_CALL(count_size, count_size(Ref(*table_expression))).WillOnce(Return(9)).WillOnce(Return(5));
    InSequence in_order;
    EXPECT_CALL(trace_model, trace_model(Ref(*table), _, 50)).WillOnce(Return(true));
    EXPECT_CALL(trace_model, trace_model(Ref(*smaller), _, 50)).WillOnce(Return(false));
    EXPECT_CALL(trace_model, trace_model(Ref(*table), _, 50)).WillOnce(Return(true));
    EXPECT_EQ(sut.solve(signature, examples, 50), table);
}

TEST_F(ModelSolverTest, TheKeptCandidateTracedLastIsNotTracedAgain) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{table, smaller}));
    EXPECT_CALL(count_size, count_size(Ref(*table_expression))).WillOnce(Return(9)).WillOnce(Return(5));
    EXPECT_CALL(trace_model, trace_model(Ref(*table), _, _)).Times(1);
    EXPECT_CALL(trace_model, trace_model(Ref(*smaller), _, _)).Times(1);
    EXPECT_EQ(sut.solve(signature, examples, 50), smaller);
}
