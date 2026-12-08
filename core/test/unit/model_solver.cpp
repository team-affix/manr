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
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const function_signature&, const std::vector<example>&), (const));
};
struct MockSynthesizeLookup {
    MOCK_METHOD(std::shared_ptr<const function_definition>, synthesize,
                (const function_signature&, const std::vector<example>&), (const));
};
struct MockTraceModel {
    MOCK_METHOD(bool, trace_model, (const function_definition&, const std::vector<example>&, size_t));
};
struct MockReduce {
    MOCK_METHOD(size_t, reduce, (expression&));
};
struct MockCollectSearched {
    MOCK_METHOD(std::vector<std::shared_ptr<const function_definition>>, collect_candidates,
                (const function_signature&, const std::vector<example>&), (const));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&), (const));
};

// Three examples, the first two the same; the deduplicator keeps the first and the last. The lookup synthesizer
// gives `lookup`, whose expression is `lookup_expression`, and tracing it succeeds. The exhaustive searches find
// nothing unless a test says so; `searched` (expression `searched_expression`, size 2) is what they find then, and the
// lookup's size is 5.
struct ModelSolverTest : public ::testing::Test {
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockSynthesizeLookup> synthesize_lookup;
    NiceMock<MockTraceModel> trace_model;
    NiceMock<MockReduce> reduce;
    NiceMock<MockCollectSearched> collect_searched;
    NiceMock<MockCountSize> count_size;
    model_solver<NiceMock<MockDeduplicate>, NiceMock<MockSynthesizeLookup>, NiceMock<MockTraceModel>,
                 NiceMock<MockReduce>, NiceMock<MockCollectSearched>, NiceMock<MockCountSize>>
        sut{deduplicate, synthesize_lookup, trace_model, reduce, collect_searched, count_size};

    type int_type{.content = std::type_index(typeid(int))};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = std::any(10)},
                                  example{.inputs = {std::any(1)}, .output = std::any(10)},
                                  example{.inputs = {std::any(2)}, .output = std::any(20)}};
    std::shared_ptr<expression> lookup_expression = std::make_shared<expression>(
        expression{.parameter_types = {&int_type}, .root = 1, .nodes = {}});
    std::shared_ptr<const function_definition> lookup = std::make_shared<const function_definition>(
        function_definition{.name = "lookup", .function_type = nullptr, .callable = {}, .expression = lookup_expression});
    std::shared_ptr<expression> searched_expression = std::make_shared<expression>(
        expression{.parameter_types = {&int_type}, .root = 2, .nodes = {}});
    std::shared_ptr<const function_definition> searched = std::make_shared<const function_definition>(
        function_definition{.name = "searched", .function_type = nullptr, .callable = {},
                            .expression = searched_expression});
    std::vector<std::shared_ptr<const function_definition>> only_searched{searched};

    void SetUp() override {
        ON_CALL(deduplicate, deduplicate(_, _))
            .WillByDefault([](const function_signature&, const std::vector<example>& rows) {
                return std::vector<example>{rows.front(), rows.back()};
            });
        ON_CALL(synthesize_lookup, synthesize(_, _)).WillByDefault(Return(lookup));
        ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(true));
        ON_CALL(reduce, reduce(_)).WillByDefault(Return(0));
        ON_CALL(collect_searched, collect_candidates(_, _))
            .WillByDefault(Return(std::vector<std::shared_ptr<const function_definition>>{}));
        ON_CALL(count_size, count_size(Ref(*lookup_expression))).WillByDefault(Return(5));
        ON_CALL(count_size, count_size(Ref(*searched_expression))).WillByDefault(Return(2));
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

TEST_F(ModelSolverTest, TheLookupIsSynthesizedOnTheDeduplicatedRows) {
    EXPECT_CALL(synthesize_lookup, synthesize(signature, _))
        .WillOnce([this](const function_signature&, const std::vector<example>& rows) {
            EXPECT_EQ(rows.size(), 2u);
            EXPECT_EQ(std::any_cast<int>(rows[1].inputs[0]), 2);
            return lookup;
        });
    sut.solve(signature, examples, 50);
}

TEST_F(ModelSolverTest, NoLookupGivesNoModelAndNothingIsTraced) {
    ON_CALL(synthesize_lookup, synthesize(_, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(trace_model, trace_model(_, _, _)).Times(0);
    EXPECT_CALL(reduce, reduce(_)).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), nullptr);
}

TEST_F(ModelSolverTest, TheLookupIsTracedOnEveryExampleWithTheBudget) {
    EXPECT_CALL(trace_model, trace_model(Ref(*lookup), _, 50))
        .WillOnce([](const function_definition&, const std::vector<example>& traced, size_t) {
            EXPECT_EQ(traced.size(), 3u);
            return true;
        });
    sut.solve(signature, examples, 50);
}

TEST_F(ModelSolverTest, ALookupThatFailsToTraceGivesNoModelAndIsNotReduced) {
    ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(false));
    EXPECT_CALL(reduce, reduce(_)).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), nullptr);
}

TEST_F(ModelSolverTest, TheTracedLookupsExpressionIsReducedAndTheLookupReturned) {
    InSequence in_order;
    EXPECT_CALL(trace_model, trace_model(_, _, _)).WillOnce(Return(true));
    EXPECT_CALL(reduce, reduce(Ref(*lookup_expression))).WillOnce(Return(3));
    EXPECT_EQ(sut.solve(signature, examples, 50), lookup);
}

TEST_F(ModelSolverTest, TheExhaustiveSearchesAreAskedOnTheDeduplicatedRows) {
    EXPECT_CALL(collect_searched, collect_candidates(signature, _))
        .WillOnce([](const function_signature&, const std::vector<example>& rows) {
            EXPECT_EQ(rows.size(), 2u);
            return std::vector<std::shared_ptr<const function_definition>>{};
        });
    sut.solve(signature, examples, 50);
}

TEST_F(ModelSolverTest, ASmallerSearchedModelIsTracedReducedAndReturned) {
    ON_CALL(collect_searched, collect_candidates(_, _)).WillByDefault(Return(only_searched));
    EXPECT_CALL(trace_model, trace_model(_, _, _)).WillRepeatedly(Return(true));
    EXPECT_CALL(reduce, reduce(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(trace_model, trace_model(Ref(*searched), _, 50)).WillOnce(Return(true));
    EXPECT_CALL(reduce, reduce(Ref(*searched_expression))).WillOnce(Return(0));
    EXPECT_EQ(sut.solve(signature, examples, 50), searched);
}

TEST_F(ModelSolverTest, ASearchedModelNoSmallerThanTheReducedOneIsDropped) {
    ON_CALL(collect_searched, collect_candidates(_, _)).WillByDefault(Return(only_searched));
    EXPECT_CALL(trace_model, trace_model(_, _, _)).WillRepeatedly(Return(true));
    EXPECT_CALL(reduce, reduce(_)).WillRepeatedly(Return(0));
    ON_CALL(count_size, count_size(Ref(*searched_expression))).WillByDefault(Return(5));
    EXPECT_CALL(reduce, reduce(Ref(*searched_expression))).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), lookup);
}

TEST_F(ModelSolverTest, ASearchedModelThatFailsToTraceIsDropped) {
    ON_CALL(collect_searched, collect_candidates(_, _)).WillByDefault(Return(only_searched));
    EXPECT_CALL(trace_model, trace_model(_, _, _)).WillRepeatedly(Return(true));
    EXPECT_CALL(reduce, reduce(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(trace_model, trace_model(Ref(*searched), _, _)).WillOnce(Return(false));
    EXPECT_CALL(reduce, reduce(Ref(*searched_expression))).Times(0);
    EXPECT_EQ(sut.solve(signature, examples, 50), lookup);
}

TEST_F(ModelSolverTest, TheSmallestOfTheSearchedModelsIsKept) {
    const std::shared_ptr<expression> larger_expression = std::make_shared<expression>(
        expression{.parameter_types = {&int_type}, .root = 3, .nodes = {}});
    const std::shared_ptr<const function_definition> larger = std::make_shared<const function_definition>(
        function_definition{.name = "larger", .function_type = nullptr, .callable = {},
                            .expression = larger_expression});
    ON_CALL(count_size, count_size(Ref(*larger_expression))).WillByDefault(Return(4));
    ON_CALL(collect_searched, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<std::shared_ptr<const function_definition>>{larger, searched}));
    EXPECT_EQ(sut.solve(signature, examples, 50), searched);
}
