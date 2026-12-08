#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/list_sum_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using rational = boost::multiprecision::cpp_rational;
using equations_t = std::vector<std::vector<rational>>;
using solution_t = std::optional<std::vector<rational>>;
using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockSolveLinear {
    using rational = boost::multiprecision::cpp_rational;
    MOCK_METHOD(solution_t, solve_linear, (equations_t), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(candidates_t, collect_candidates, (const function_signature&, const std::vector<example>&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature list → integer over the rows [2, 1] → 35, [3] → 35, [1] → 15, [] → 5, [2] → 25, [2, 2] → 45: the sum of
// g(x) = 10·x from 5. The elements are unknowns in the order first seen (2, 1, 3), after the constant. The solver
// answers c = 5, g(2) = 20, g(1) = 10, g(3) = 30 unless a test says otherwise. The collector proposes `tenfold`, a
// definition of three nodes; the literal maker names each literal by its value; the term writer keeps its term.
struct ListSumSynthesizerTest : public ::testing::Test {
    NiceMock<MockSolveLinear> solve_linear;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type list_type{.content = std::type_index(typeid(integer_list))};
    std::shared_ptr<const function_definition> add = make_sized("add", 0);
    std::shared_ptr<const function_definition> map = make_sized("map", 0);
    std::shared_ptr<const function_definition> fold = make_sized("fold", 0);
    std::shared_ptr<const function_definition> tenfold = make_sized("tenfold", 3);
    list_sum_synthesizer<NiceMock<MockSolveLinear>, NiceMock<MockCollectCandidates>, NiceMock<MockMakeLiteral>,
                         NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>
        sut{solve_linear, collect_candidates, make_literal, write_term, make_definition, &integer_type, &list_type,
            add,          map,                fold};

    function_signature signature{.parameter_types = {&list_type}, .return_type = &integer_type};
    std::vector<example> rows{make_row({2, 1}, 35), make_row({3}, 35), make_row({1}, 15),
                              make_row({}, 5),      make_row({2}, 25), make_row({2, 2}, 45)};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_sized("summed", 0);
    term handed{.content = term::param{.index = 99}};

    void SetUp() override {
        ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({5, 20, 10, 30})));
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{tenfold}));
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([](const type*, std::any value) {
            return make_sized(std::any_cast<const integer&>(value).str(), 0);
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            handed = built;
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    // A definition whose syntax has `node_count` params, or none at all for 0.
    static std::shared_ptr<const function_definition> make_sized(std::string name, size_t node_count) {
        std::shared_ptr<expression> syntax;
        if (node_count > 0) {
            std::map<node_id, node> nodes;
            for (size_t id = 0; id < node_count; ++id)
                nodes.emplace(id, node{.content = node::param{.index = 0}});
            syntax = std::make_shared<expression>(
                ::expression{.parameter_types = {}, .root = 0, .nodes = std::move(nodes)});
        }
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = std::move(syntax)});
    }
    static example make_row(std::vector<int> elements, int output) {
        integer_list list;
        for (const int element : elements)
            list.push_back(integer(element));
        return example{.inputs = {std::any(std::move(list))}, .output = std::any(integer(output))};
    }
    static solution_t make_solution(std::vector<rational> values) {
        return solution_t(std::move(values));
    }
    static std::string print_term(const term& printed) {
        if (const term::param* const param = std::get_if<term::param>(&printed.content))
            return "x" + std::to_string(param->index);
        if (const term::reference* const reference = std::get_if<term::reference>(&printed.content))
            return "&" + reference->definition->name;
        const term::call& call = std::get<term::call>(printed.content);
        std::string text = call.definition->name;
        if (call.children.empty()) return text;
        text += "(";
        for (size_t index = 0; index < call.children.size(); ++index)
            text += (index == 0 ? "" : ",") + print_term(call.children[index]);
        return text + ")";
    }
};

}

TEST_F(ListSumSynthesizerTest, ANonIntegerReturnTypeGivesNothing) {
    const function_signature list_signature{.parameter_types = {&list_type}, .return_type = &list_type};
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(list_signature, rows), nullptr);
}

TEST_F(ListSumSynthesizerTest, NoListInputGivesNothing) {
    const function_signature integer_input{.parameter_types = {&integer_type}, .return_type = &integer_type};
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(integer_input, {example{.inputs = {std::any(integer(1))}, .output = std::any(integer(1))}}),
              nullptr);
}

TEST_F(ListSumSynthesizerTest, OnlyEmptyListsGiveNothing) {
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {make_row({}, 0), make_row({}, 0), make_row({}, 0)}), nullptr);
}

TEST_F(ListSumSynthesizerTest, TheRowsMustNumberTwoMoreThanTheDistinctElements) {
    rows.pop_back();
    rows.pop_back();
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListSumSynthesizerTest, EachRowCountsEachElementAfterTheConstantThenGivesItsOutput) {
    EXPECT_CALL(solve_linear, solve_linear(equations_t{{1, 1, 1, 0, 35},
                                                       {1, 0, 0, 1, 35},
                                                       {1, 0, 1, 0, 15},
                                                       {1, 0, 0, 0, 5},
                                                       {1, 1, 0, 0, 25},
                                                       {1, 2, 0, 0, 45}}))
        .WillOnce(Return(make_solution({5, 20, 10, 30})));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(ListSumSynthesizerTest, TheElementFunctionIsCollectedOnTheDistinctElementsAndTheirSolvedValues) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& element_signature, const std::vector<example>& elements) {
            EXPECT_EQ(element_signature.parameter_types, std::vector<const type*>{&integer_type});
            EXPECT_EQ(element_signature.return_type, &integer_type);
            EXPECT_EQ(elements.size(), 3u);
            std::vector<std::pair<integer, integer>> pairs;
            for (const example& element : elements)
                pairs.emplace_back(std::any_cast<const integer&>(element.inputs[0]),
                                   std::any_cast<const integer&>(element.output));
            EXPECT_EQ(pairs, (std::vector<std::pair<integer, integer>>{{1, 10}, {2, 20}, {3, 30}}));
            return candidates_t{tenfold};
        });
    sut.synthesize(signature, rows);
}

TEST_F(ListSumSynthesizerTest, FoldsAddFromTheConstantOverTheMappedListAndNamesItSummed) {
    EXPECT_CALL(make_literal, make_literal(&integer_type, _)).WillOnce([](const type*, std::any value) {
        EXPECT_EQ(std::any_cast<const integer&>(value), integer(5));
        return make_sized("5", 0);
    });
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("summed", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(print_term(handed), "fold(&add,5,map(&tenfold,x0))");
}

TEST_F(ListSumSynthesizerTest, TheSmallestCandidateIsTheElementFunction) {
    const std::shared_ptr<const function_definition> smaller = make_sized("smaller", 2);
    const std::shared_ptr<const function_definition> larger = make_sized("larger", 4);
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(candidates_t{tenfold, smaller, larger}));
    sut.synthesize(signature, rows);
    EXPECT_EQ(print_term(handed), "fold(&add,5,map(&smaller,x0))");
}

TEST_F(ListSumSynthesizerTest, NoSolutionGivesNothing) {
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(solution_t{}));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListSumSynthesizerTest, AFractionalValueGivesNothing) {
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({5, 20, rational(1, 2), 30})));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListSumSynthesizerTest, NoCandidateGivesNothing) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{}));
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListSumSynthesizerTest, TheListInputIsFoundAmongTheInputs) {
    const function_signature two_inputs{.parameter_types = {&integer_type, &list_type}, .return_type = &integer_type};
    std::vector<example> shifted;
    for (const example& row : rows)
        shifted.push_back(example{.inputs = {std::any(integer(0)), row.inputs[0]}, .output = row.output});
    EXPECT_EQ(sut.synthesize(two_inputs, shifted), made);
    EXPECT_EQ(print_term(handed), "fold(&add,5,map(&tenfold,x1))");
}
