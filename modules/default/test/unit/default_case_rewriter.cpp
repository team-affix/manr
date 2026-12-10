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
#include "rules/default_case_rewriter.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;
using definition_t = std::shared_ptr<const function_definition>;
using candidates_t = std::vector<definition_t>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(candidates_t, collect_candidates, (const function_signature&, const std::vector<example>&), (const));
};
struct MockFindSplits {
    MOCK_METHOD(bank_t, find_splits, (const bank_t&), (const));
};
struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockReadTerm {
    MOCK_METHOD(term, read_term, (const expression&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>), ());
};
struct MockMakeLiteral {
    MOCK_METHOD(definition_t, make_literal, (const type*, std::any), (const));
};
struct MockMakeCase {
    MOCK_METHOD(definition_t, make_case, (const type*, size_t, const function_signature&), (const));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

// The cut is a whole case over one int param, built as a real expression: case(x0, k0, &a0, k1, &a1, …, &default, x0).
// Keys are ints, made as literal definitions named by their value; arms are int → int definitions with bodies of
// three nodes. Values are ints and bools, compared and printed as such. The bank is a fixture member, empty unless a
// test fills it; splits and collected candidates are none unless a test says so. Every term handed to the term writer
// is kept, printed by names, except a bare param (a case's subject, x0, which reads as the identity); a made definition
// is named as asked and holds what was written. The helper name is `helper`; the case maker gives `case`.
struct DefaultCaseRewriterTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockFindSplits> find_splits;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockReadTerm> read_term;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockMakeCase> make_case;
    NiceMock<MockMakeName> make_name;

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type unary_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    function_signature arm_signature{.parameter_types = {&int_type}, .return_type = &int_type};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    type case_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    definition_t case_definition = make_definition_named("case", &case_type, {}, nullptr);
    definition_t made_case = make_definition_named("case", nullptr, {}, nullptr);
    bank_t bank;
    function_definition::callable_t identity = [](record&, size_t&, const std::any* arguments) {
        return arguments[0];
    };
    expression model{.parameter_types = {&int_type}, .root = 0, .nodes = {}};
    std::vector<std::string> written;

    using sut_t = default_case_rewriter<NiceMock<MockEnumerateTerms>, NiceMock<MockCollectCandidates>,
                                NiceMock<MockFindSplits>, NiceMock<MockCompareValues>, NiceMock<MockPrintValue>,
                                NiceMock<MockReadTerm>, NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>,
                                NiceMock<MockMakeLiteral>, NiceMock<MockMakeCase>, NiceMock<MockMakeName>>;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{}));
        ON_CALL(find_splits, find_splits(_)).WillByDefault(Return(bank_t{}));
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([this](const type* compared, const std::any& left, const std::any& right) {
                if (compared == &bool_type) return std::any_cast<bool>(left) == std::any_cast<bool>(right);
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(print_value, print_value(_, _)).WillByDefault([this](const type* printed, const std::any& value) {
            return print_any(printed, value);
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*> parameter_types,
                                                                   const term& built) {
            if (!std::holds_alternative<term::param>(built.content)) written.push_back(print_term(built));
            return std::make_shared<expression>(
                ::expression{.parameter_types = std::move(parameter_types), .root = 0, .nodes = {}});
        });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([this](std::string name, std::shared_ptr<expression> syntax) {
                const bool subject = name == "subject";
                return make_definition_named(std::move(name), &unary_type, subject ? identity : nullptr,
                                             std::move(syntax));
            });
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([this](const type* literal_type, std::any value) {
            return make_definition_named(print_any(literal_type, value), nullptr, {}, nullptr);
        });
        ON_CALL(make_case, make_case(_, _, _)).WillByDefault(Return(made_case));
        ON_CALL(make_name, make_name()).WillByDefault(Return(std::string("helper")));
    }
    sut_t make_sut(size_t max_rewrites) {
        return sut_t{enumerate_terms, collect_candidates, find_splits, compare_values, print_value, read_term,
                     write_term,      make_definition,    make_literal, make_case,     make_name,   max_rewrites};
    }
    std::string print_any(const type* printed, const std::any& value) const {
        if (printed == &bool_type) return std::any_cast<bool>(value) ? "true" : "false";
        return std::to_string(std::any_cast<int>(value));
    }
    static definition_t make_definition_named(std::string name, const type* function_type,
                                              function_definition::callable_t callable,
                                              std::shared_ptr<expression> syntax) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = std::move(callable),
            .expression = std::move(syntax)});
    }
    // An int → int arm whose body has `body_size` nodes, giving -1000 on every input: it fits no row.
    definition_t make_arm(std::string name, size_t body_size) const {
        return make_computing_arm(std::move(name), body_size, [](record&, size_t&, const std::any*) {
            return std::any(-1000);
        });
    }
    // An int → int arm whose body has `body_size` nodes, computed by `callable`.
    definition_t make_computing_arm(std::string name, size_t body_size,
                                    function_definition::callable_t callable) const {
        std::map<node_id, node> nodes;
        for (size_t id = 0; id < body_size; ++id)
            nodes.emplace(id, node{.content = node::param{.index = 0}});
        return make_definition_named(std::move(name), &unary_type, std::move(callable),
                                     std::make_shared<expression>(::expression{
                                         .parameter_types = {&int_type}, .root = 0, .nodes = std::move(nodes)}));
    }
    static definition_t make_key(int value) {
        return make_definition_named(std::to_string(value), nullptr,
                                     [value](record&, size_t&, const std::any*) { return std::any(value); }, nullptr);
    }
    // Writes case(x0, keys…, &fallback, x0) into the model, rooted at 0.
    void make_case_model(std::vector<std::pair<int, definition_t>> keyed, definition_t fallback) {
        model.nodes.clear();
        node_id next = 1;
        std::vector<node_id> children;
        model.nodes.emplace(next, node{.content = node::param{.index = 0}});
        children.push_back(next++);
        for (const auto& [key, arm] : keyed) {
            model.nodes.emplace(next, node{.content = node::call{.definition = make_key(key), .children = {}}});
            children.push_back(next++);
            model.nodes.emplace(next, node{.content = node::reference{.definition = arm}});
            children.push_back(next++);
        }
        model.nodes.emplace(next, node{.content = node::reference{.definition = fallback}});
        children.push_back(next++);
        model.nodes.emplace(next, node{.content = node::param{.index = 0}});
        children.push_back(next++);
        model.nodes.emplace(0, node{.content = node::call{.definition = case_definition, .children = children}});
    }
    traced_cut make_traced(std::vector<std::pair<int, int>> rows) {
        traced_cut traced{.cut = cut{.expression = &model, .root = 0, .frontier = {}},
                          .region = cut_region{.interior = {0}, .edges = {}, .reads_arguments = true},
                          .signature = signature,
                          .rows = {}};
        for (const auto& [input, output] : rows)
            traced.rows.push_back(cut_row{.evaluation = nullptr,
                                          .trace_record = nullptr,
                                          .example = example{.inputs = {std::any(input)}, .output = std::any(output)},
                                          .interior_steps = 0});
        return traced;
    }
    default_banked_term make_banked(std::string name, const type* value_type, std::vector<std::any> values,
                            size_t size) const {
        return default_banked_term{.built = term{.content = term::call{.definition = make_definition_named(
                                                                   std::move(name), nullptr, {}, nullptr),
                                                               .children = {}}},
                           .value_type = value_type,
                           .values = std::move(values),
                           .size = size};
    }
    static std::vector<std::any> make_ints(std::vector<int> values) {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(value));
        return held;
    }
    static std::vector<std::any> make_bools(std::vector<bool> values) {
        std::vector<std::any> held;
        for (const bool value : values)
            held.push_back(std::any(value));
        return held;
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

TEST_F(DefaultCaseRewriterTest, ACutWithAFrontierGivesNothing) {
    make_case_model({{2, make_arm("a", 3)}}, make_arm("fallback", 3));
    traced_cut traced = make_traced({{2, 4}});
    traced.cut.frontier = {1};
    const sut_t sut = make_sut(4);
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.rewrite_cut(traced).empty());
}

TEST_F(DefaultCaseRewriterTest, ACutRootedAtAnythingButACaseGivesNothing) {
    model.nodes.emplace(0, node{.content = node::call{.definition = make_arm("other", 1), .children = {}}});
    const sut_t sut = make_sut(4);
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.rewrite_cut(make_traced({{2, 4}})).empty());
}

TEST_F(DefaultCaseRewriterTest, ArmsATermFitsShareOneHelperAndFallToTheDefaultWhenItFitsTheDefaultToo) {
    // The default sees no rows, so x·x fits it, and the squared arms drop to it.
    make_case_model({{2, make_arm("sq2", 3)}, {3, make_arm("sq3", 3)}, {4, make_arm("line4", 3)}},
                    make_arm("fallback", 3));
    bank = {make_banked("square", &int_type, make_ints({4, 9, 16}), 3)};
    const sut_t sut = make_sut(4);
    EXPECT_CALL(make_case, make_case(&int_type, 1, arm_signature)).WillOnce(Return(made_case));
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(rewrites[0]->name, "helper");
    EXPECT_EQ(written, (std::vector<std::string>{"square", "case(x0,4,&line4,&helper,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, ArmsAreKeptWhenTheSharedTermMissesTheDefaultsRows) {
    make_case_model({{2, make_arm("sq2", 3)}, {3, make_arm("sq3", 3)}, {4, make_arm("line4", 3)}},
                    make_arm("fallback", 3));
    bank = {make_banked("square", &int_type, make_ints({4, 9, 16, 49}), 3)};
    const sut_t sut = make_sut(4);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {7, 0}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(written, (std::vector<std::string>{"square", "case(x0,2,&helper,3,&helper,4,&line4,&fallback,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, ATermThatFitsOnlyOneArmWithRowsIsNotShared) {
    make_case_model({{2, make_arm("sq2", 3)}, {3, make_arm("other3", 3)}}, make_arm("fallback", 3));
    bank = {make_banked("square", &int_type, make_ints({4, 9, 16}), 3)};
    const sut_t sut = make_sut(4);
    EXPECT_TRUE(sut.rewrite_cut(make_traced({{2, 4}, {3, 0}, {4, 0}})).empty());
}

TEST_F(DefaultCaseRewriterTest, ATermLargerThanTheBodiesAndArmsItSavesIsNotShared) {
    // Two bodies of one node and two arms of two nodes each save 6; the term costs 7.
    make_case_model({{2, make_arm("sq2", 1)}, {3, make_arm("sq3", 1)}, {4, make_arm("line4", 3)}},
                    make_arm("fallback", 3));
    bank = {make_banked("square", &int_type, make_ints({4, 9, 16, 49}), 7)};
    const sut_t sut = make_sut(4);
    EXPECT_TRUE(sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {7, 0}})).empty());
}

TEST_F(DefaultCaseRewriterTest, NoMoreSharesThanTheMaxRewritesAreProposedTheLargestGainFirst) {
    make_case_model({{2, make_arm("sq2", 3)}, {3, make_arm("sq3", 3)}, {4, make_arm("line4", 3)}},
                    make_arm("fallback", 3));
    bank = {make_banked("long_square", &int_type, make_ints({4, 9, 16, 49}), 5),
            make_banked("square", &int_type, make_ints({4, 9, 16, 49}), 3)};
    const sut_t sut = make_sut(1);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {7, 0}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(written.front(), "square");
}

TEST_F(DefaultCaseRewriterTest, ACandidateForTwoNeighbouringArmsIsSharedByThem) {
    make_case_model({{1, make_arm("a1", 3)}, {2, make_arm("a2", 3)}, {3, make_arm("a3", 3)}},
                    make_arm("fallback", 3));
    std::map<node_id, node> plus_ten_nodes{{0, node{.content = node::param{.index = 0}}},
                                           {1, node{.content = node::param{.index = 0}}},
                                           {2, node{.content = node::param{.index = 0}}}};
    const definition_t plus_ten = make_definition_named(
        "plus_ten", &unary_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(std::any_cast<int>(arguments[0]) + 10); },
        std::make_shared<expression>(
            ::expression{.parameter_types = {&int_type}, .root = 0, .nodes = std::move(plus_ten_nodes)}));
    EXPECT_CALL(collect_candidates, collect_candidates(signature, _))
        .WillRepeatedly([plus_ten](const function_signature&, const std::vector<example>& rows) {
            const bool first_pair = rows.size() == 2 && std::any_cast<int>(rows[0].inputs[0]) == 1 &&
                                    std::any_cast<int>(rows[1].inputs[0]) == 2;
            return first_pair ? candidates_t{plus_ten} : candidates_t{};
        });
    EXPECT_CALL(read_term, read_term(_)).WillRepeatedly([plus_ten](const expression& read) {
        if (&read != plus_ten->expression.get()) return term{};
        return term{.content = term::call{.definition = make_definition_named("x_plus_10", nullptr, {}, nullptr),
                                          .children = {}}};
    });
    const sut_t sut = make_sut(4);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{1, 11}, {2, 12}, {3, 0}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(written, (std::vector<std::string>{"x_plus_10", "case(x0,3,&a3,&helper,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, ArmsSharingHelpersAreRekeyedByASplitThatTellsTheHelpersApart) {
    const definition_t square = make_computing_arm("square", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[0]));
    });
    const definition_t line = make_computing_arm("line", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + 1);
    });
    make_case_model({{2, square}, {3, square}, {4, line}, {5, line}}, make_arm("fallback", 3));
    const shared_bank_t enumerated = std::make_shared<const bank_t>(bank);
    ON_CALL(enumerate_terms, enumerate_terms(_, _)).WillByDefault(Return(enumerated));
    EXPECT_CALL(find_splits, find_splits(_)).WillOnce([this, enumerated](const bank_t& searched) {
        EXPECT_EQ(&searched, enumerated.get());
        return bank_t{make_banked("small", &bool_type, make_bools({true, true, false, false}), 3)};
    });
    EXPECT_CALL(make_case, make_case(&bool_type, 1, arm_signature)).WillOnce(Return(made_case));
    const sut_t sut = make_sut(4);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {5, 6}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(written, (std::vector<std::string>{"case(small,false,&line,&square,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, AKeyGivingOneValueForTwoHelpersIsSkipped) {
    const definition_t square = make_computing_arm("square", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[0]));
    });
    const definition_t line = make_computing_arm("line", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + 1);
    });
    make_case_model({{2, square}, {3, square}, {4, line}, {5, line}}, make_arm("fallback", 3));
    bank = {make_banked("even", &bool_type, make_bools({true, false, true, false}), 1)};
    ON_CALL(find_splits, find_splits(_)).WillByDefault([this](const bank_t&) {
        return bank_t{make_banked("small", &bool_type, make_bools({true, true, false, false}), 3)};
    });
    const sut_t sut = make_sut(4);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {5, 6}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(written, (std::vector<std::string>{"case(small,false,&line,&square,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, TheSmallestKeyThatTellsTheHelpersApartIsUsed) {
    const definition_t square = make_computing_arm("square", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[0]));
    });
    const definition_t line = make_computing_arm("line", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + 1);
    });
    make_case_model({{2, square}, {3, square}, {4, line}, {5, line}}, make_arm("fallback", 3));
    bank = {make_banked("large", &bool_type, make_bools({false, false, true, true}), 2)};
    ON_CALL(find_splits, find_splits(_)).WillByDefault([this](const bank_t&) {
        return bank_t{make_banked("small", &bool_type, make_bools({true, true, false, false}), 3)};
    });
    const sut_t sut = make_sut(4);
    sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {5, 6}}));
    EXPECT_EQ(written, (std::vector<std::string>{"case(large,true,&line,&square,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, ArmsWithHelpersOfTheirOwnAreNotRekeyed) {
    // A flat case on `small` would only move the lookup's keys.
    const definition_t square = make_computing_arm("square", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[0]));
    });
    const definition_t shifted = make_computing_arm("shifted", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + 6);
    });
    make_case_model({{2, square}, {3, shifted}}, make_arm("fallback", 3));
    ON_CALL(find_splits, find_splits(_)).WillByDefault([this](const bank_t&) {
        return bank_t{make_banked("small", &bool_type, make_bools({true, false}), 3)};
    });
    const sut_t sut = make_sut(4);
    EXPECT_TRUE(sut.rewrite_cut(make_traced({{2, 4}, {3, 9}})).empty());
}

TEST_F(DefaultCaseRewriterTest, AConditionOneHelperFitsOnOneSideSplitsItFromTheRestOfTheTable) {
    const definition_t square = make_computing_arm("square", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[0]));
    });
    const definition_t line = make_computing_arm("line", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + 1);
    });
    const definition_t other = make_computing_arm("other", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(3 * std::any_cast<int>(arguments[0]) - 8);
    });
    make_case_model({{2, square}, {3, square}, {4, line}, {5, other}}, make_arm("fallback", 3));
    ON_CALL(find_splits, find_splits(_)).WillByDefault([this](const bank_t&) {
        return bank_t{make_banked("small", &bool_type, make_bools({true, true, false, false}), 3)};
    });
    const sut_t sut = make_sut(4);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {5, 7}}));
    ASSERT_EQ(rewrites.size(), 1u);
    EXPECT_EQ(written, (std::vector<std::string>{"case(x0,4,&line,5,&other,&fallback,x0)",
                                                 "case(small,true,&square,&helper,x0)"}));
}

TEST_F(DefaultCaseRewriterTest, TheRestOfASplitIsItsOwnFlatCaseWhenItHasOne) {
    const definition_t square = make_computing_arm("square", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[0]));
    });
    const definition_t line = make_computing_arm("line", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + 1);
    });
    const definition_t other = make_computing_arm("other", 3, [](record&, size_t&, const std::any* arguments) {
        return std::any(3 * std::any_cast<int>(arguments[0]) - 8);
    });
    make_case_model({{2, square}, {3, square}, {4, line}, {5, line}, {6, other}, {7, other}},
                    make_arm("fallback", 3));
    ON_CALL(find_splits, find_splits(_)).WillByDefault([this](const bank_t&) {
        return bank_t{make_banked("small", &bool_type, make_bools({true, true, false, false, false, false}), 3),
                      make_banked("mid", &bool_type, make_bools({true, true, true, true, false, false}), 3)};
    });
    const sut_t sut = make_sut(4);
    const candidates_t rewrites = sut.rewrite_cut(make_traced({{2, 4}, {3, 9}, {4, 5}, {5, 6}, {6, 10}, {7, 13}}));
    ASSERT_EQ(rewrites.size(), 2u);
    EXPECT_EQ(written, (std::vector<std::string>{"case(mid,false,&other,&line,x0)",
                                                 "case(small,true,&square,&helper,x0)",
                                                 "case(small,false,&line,&square,x0)",
                                                 "case(mid,false,&other,&helper,x0)"}));
}
