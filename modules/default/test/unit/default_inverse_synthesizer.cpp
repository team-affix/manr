#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/default_inverse_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockCollectCandidates {
    MOCK_METHOD(candidates_t, collect_candidates, (const function_signature&, const std::vector<example>&), (const));
};
struct MockReadTerm {
    MOCK_METHOD(term, read_term, (const expression&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature int → int over the rows 1 → 20, 2 → 40. The outer definition `scale` takes a long to an int, and its
// inverse `unscale` divides an int by ten into a long, so the inner rows are 1 → 2, 2 → 4 of type long. Inner
// candidates are definitions whose syntax has as many nodes as asked; the term reader reads each as a reference to
// it. The term writer keeps the term it is handed.
struct DefaultInverseSynthesizerTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockReadTerm> read_term;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type int_type{.content = std::type_index(typeid(int))};
    type long_type{.content = std::type_index(typeid(long))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type scale_type{.content = function_signature{.parameter_types = {&long_type}, .return_type = &int_type}};
    type to_bool_type{.content = function_signature{.parameter_types = {&long_type}, .return_type = &bool_type}};
    type unscale_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &long_type}};
    std::vector<size_t> recorded_steps;
    std::shared_ptr<const function_definition> scale = make_defined("scale", &scale_type, {}, 0);
    std::shared_ptr<const function_definition> unscale = make_defined(
        "unscale", &unscale_type,
        [this](record&, size_t& remaining_steps, const std::any* arguments) {
            recorded_steps.push_back(remaining_steps);
            return std::any(long(std::any_cast<int>(arguments[0]) / 10));
        },
        0);
    std::shared_ptr<const function_definition> failing = make_defined(
        "failing", &unscale_type,
        [](record&, size_t&, const std::any*) -> std::any {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        0);
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<example> rows{example{.inputs = {std::any(1)}, .output = std::any(20)},
                              example{.inputs = {std::any(2)}, .output = std::any(40)}};
    std::shared_ptr<const function_definition> doubled = make_defined("doubled", nullptr, {}, 3);
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_defined("inverted", nullptr, {}, 0);
    std::string handed;

    using sut_t = default_inverse_synthesizer<NiceMock<MockCollectCandidates>, NiceMock<MockReadTerm>,
                                              NiceMock<MockWriteTerm>,
                                      NiceMock<MockMakeDefinition>>;

    void SetUp() override {
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{doubled}));
        ON_CALL(read_term, read_term(_)).WillByDefault([](const expression& read) {
            const node::call& marker = std::get<node::call>(read.nodes.at(0).content);
            return term{.content = term::reference{.definition = marker.definition}};
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            const term::call& outer = std::get<term::call>(built.content);
            handed = outer.definition->name + "(" +
                     std::get<term::reference>(outer.children.at(0).content).definition->name + ")";
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    sut_t make_sut(std::vector<sut_t::pair_t> inverses, size_t steps_per_call) {
        return sut_t{collect_candidates, read_term, write_term, make_definition, std::move(inverses), steps_per_call};
    }
    // A definition whose syntax has `node_count` nodes; node 0 is a call naming a marker of the same name.
    static std::shared_ptr<const function_definition> make_defined(std::string name, const type* function_type,
                                                                   function_definition::callable_t callable,
                                                                   size_t node_count) {
        std::shared_ptr<expression> syntax;
        if (node_count > 0) {
            const std::shared_ptr<const function_definition> marker = std::make_shared<const function_definition>(
                function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
            std::map<node_id, node> nodes{{0, node{.content = node::call{.definition = marker, .children = {}}}}};
            for (size_t id = 1; id < node_count; ++id)
                nodes.emplace(id, node{.content = node::param{.index = 0}});
            syntax = std::make_shared<expression>(
                ::expression{.parameter_types = {}, .root = 0, .nodes = std::move(nodes)});
        }
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = std::move(callable),
            .expression = std::move(syntax)});
    }
};

}

TEST_F(DefaultInverseSynthesizerTest, TheInnerRowsAreTheOutputsMappedBackThroughTheInverse) {
    const sut_t sut = make_sut({{scale, unscale}}, 1000);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& inner, const std::vector<example>& inner_rows) {
            EXPECT_EQ(inner.parameter_types, signature.parameter_types);
            EXPECT_EQ(inner.return_type, &long_type);
            EXPECT_EQ(inner_rows.size(), 2u);
            EXPECT_EQ(std::any_cast<int>(inner_rows[1].inputs[0]), 2);
            EXPECT_EQ(std::any_cast<long>(inner_rows[0].output), 2);
            EXPECT_EQ(std::any_cast<long>(inner_rows[1].output), 4);
            return candidates_t{doubled};
        });
    sut.synthesize(signature, rows);
}

TEST_F(DefaultInverseSynthesizerTest, TheOuterCallIsPutAroundTheInnerCandidateAndNamedInverted) {
    const sut_t sut = make_sut({{scale, unscale}}, 1000);
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("inverted", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "scale(doubled)");
}

TEST_F(DefaultInverseSynthesizerTest, TheSmallestInnerCandidateIsUsed) {
    const std::shared_ptr<const function_definition> smaller = make_defined("smaller", nullptr, {}, 1);
    const std::shared_ptr<const function_definition> larger = make_defined("larger", nullptr, {}, 5);
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{doubled, smaller, larger}));
    const sut_t sut = make_sut({{scale, unscale}}, 1000);
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "scale(smaller)");
}

TEST_F(DefaultInverseSynthesizerTest, AnOuterDefinitionOfAnotherReturnTypeIsSkipped) {
    const std::shared_ptr<const function_definition> to_bool = make_defined("to_bool", &to_bool_type, {}, 0);
    const sut_t sut = make_sut({{to_bool, unscale}}, 1000);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultInverseSynthesizerTest, AnInverseThatFailsOnARowIsSkipped) {
    const sut_t sut = make_sut({{scale, failing}, {scale, unscale}}, 1000);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(1);
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(DefaultInverseSynthesizerTest, NoInnerCandidateGivesNothing) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{}));
    const sut_t sut = make_sut({{scale, unscale}}, 1000);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultInverseSynthesizerTest, EveryInverseCallIsHandedTheStepsPerCall) {
    const sut_t sut = make_sut({{scale, unscale}}, 7);
    sut.synthesize(signature, rows);
    EXPECT_EQ(recorded_steps, (std::vector<size_t>{7, 7}));
}
