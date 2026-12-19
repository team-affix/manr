#include <cstddef>
#include <limits>
#include <memory>
#include <set>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_and_callable.hpp"
#include "infrastructure/boolean_constant_callable.hpp"
#include "infrastructure/boolean_not_callable.hpp"
#include "infrastructure/boolean_or_callable.hpp"
#include "infrastructure/boolean_xor_callable.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "rules/boolean_law_maker.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"

namespace {

using definition_t = std::shared_ptr<const function_definition>;

// The primitives are inputs, made as the module makes them. Variables are params 0..2, so an assignment of bits by
// variable index gives a variable named twice the same bit wherever it appears.
struct BooleanLawMakerTest : public ::testing::Test {
    primitive_maker primitives;
    definition_t and_definition = primitives.make_primitive("and", 2, boolean_and_callable());
    definition_t or_definition = primitives.make_primitive("or", 2, boolean_or_callable());
    definition_t xor_definition = primitives.make_primitive("xor", 2, boolean_xor_callable());
    definition_t not_definition = primitives.make_primitive("not", 1, boolean_not_callable());
    definition_t true_definition = primitives.make_primitive("true", 0, boolean_constant_callable(true));
    definition_t false_definition = primitives.make_primitive("false", 0, boolean_constant_callable(false));

    boolean_law_maker sut{and_definition, or_definition, xor_definition, not_definition, true_definition, false_definition};

    term x = variable(0);
    term y = variable(1);
    term z = variable(2);
    term yes = call(true_definition, {});
    term no = call(false_definition, {});
    term not_x = call(not_definition, {x});
    term not_y = call(not_definition, {y});
    term x_xor_y = call(xor_definition, {x, y});
    term xor_spelled = call(or_definition, {call(and_definition, {x, not_y}), call(and_definition, {not_x, y})});
    term xnor_spelled = call(or_definition, {call(and_definition, {x, y}), call(and_definition, {not_x, not_y})});

    static term variable(size_t index) {
        return term{.content = term::param{.index = index}};
    }

    static term call(const definition_t& definition, std::vector<term> children) {
        return term{.content = term::call{.definition = definition, .children = std::move(children)}};
    }

    // The bits a term gives on every row at once, each variable's column by its index.
    static bit_column evaluate(const term& evaluated, const columns& bits) {
        if (const term::param* param = std::get_if<term::param>(&evaluated.content)) return bits.bits.at(param->index);
        const term::call& called = std::get<term::call>(evaluated.content);
        columns arguments{.row_count = bits.row_count, .bits = {}};
        for (const term& child : called.children)
            arguments.bits.push_back(evaluate(child, bits));
        record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = std::numeric_limits<size_t>::max();
        return called.definition->callable(scratch, remaining_steps, arguments);
    }

    // Nodes, each variable counting as one.
    static size_t count_nodes(const term& counted) {
        const term::call* called = std::get_if<term::call>(&counted.content);
        if (called == nullptr) return 1;
        size_t nodes = 1;
        for (const term& child : called->children)
            nodes += count_nodes(child);
        return nodes;
    }

    static void collect_variables(const term& searched, std::set<size_t>& variables) {
        if (const term::param* param = std::get_if<term::param>(&searched.content)) {
            variables.insert(param->index);
            return;
        }
        for (const term& child : std::get<term::call>(searched.content).children)
            collect_variables(child, variables);
    }

    static bool same_term(const term& left, const term& right) {
        const term::param* left_param = std::get_if<term::param>(&left.content);
        const term::param* right_param = std::get_if<term::param>(&right.content);
        if (left_param != nullptr || right_param != nullptr)
            return left_param != nullptr && right_param != nullptr && left_param->index == right_param->index;
        const term::call& left_call = std::get<term::call>(left.content);
        const term::call& right_call = std::get<term::call>(right.content);
        if (left_call.definition != right_call.definition) return false;
        if (left_call.children.size() != right_call.children.size()) return false;
        for (size_t index = 0; index < left_call.children.size(); ++index)
            if (!same_term(left_call.children[index], right_call.children[index])) return false;
        return true;
    }

    static bool holds_law(const std::vector<law>& laws, const term& pattern, const term& rewrite) {
        for (const law& held : laws)
            if (same_term(held.pattern, pattern) && same_term(held.rewrite, rewrite)) return true;
        return false;
    }

    // Every law gives the same bits on both sides on all eight assignments, one row each, evaluated at once.
    static void expect_sound(const std::vector<law>& laws) {
        columns assignments{.row_count = 8, .bits = {}};
        for (size_t variable = 0; variable < 3; ++variable) {
            std::vector<bool> column(8);
            for (size_t row = 0; row < 8; ++row)
                column[row] = ((row >> variable) & 1) != 0;
            assignments.bits.push_back(bit_column::pack(column));
        }
        for (size_t index = 0; index < laws.size(); ++index)
            EXPECT_EQ(evaluate(laws[index].pattern, assignments), evaluate(laws[index].rewrite, assignments))
                << "law " << index;
    }

    static void expect_rewrite_reads_only_pattern_variables(const std::vector<law>& laws) {
        for (size_t index = 0; index < laws.size(); ++index) {
            std::set<size_t> pattern_variables;
            std::set<size_t> rewrite_variables;
            collect_variables(laws[index].pattern, pattern_variables);
            collect_variables(laws[index].rewrite, rewrite_variables);
            for (const size_t read : rewrite_variables)
                EXPECT_TRUE(pattern_variables.contains(read)) << "law " << index << " reads variable " << read;
        }
    }
};

}

TEST_F(BooleanLawMakerTest, MakesLawsOfBothKinds) {
    const law_book laws = sut.make_laws();
    EXPECT_FALSE(laws.nongrowing.empty());
    EXPECT_FALSE(laws.growing.empty());
}

TEST_F(BooleanLawMakerTest, EveryNongrowingLawIsSound) {
    expect_sound(sut.make_laws().nongrowing);
}

TEST_F(BooleanLawMakerTest, EveryGrowingLawIsSound) {
    expect_sound(sut.make_laws().growing);
}

TEST_F(BooleanLawMakerTest, EveryNongrowingRewriteReadsOnlyVariablesOfItsPattern) {
    expect_rewrite_reads_only_pattern_variables(sut.make_laws().nongrowing);
}

TEST_F(BooleanLawMakerTest, EveryGrowingRewriteReadsOnlyVariablesOfItsPattern) {
    expect_rewrite_reads_only_pattern_variables(sut.make_laws().growing);
}

TEST_F(BooleanLawMakerTest, EveryNongrowingRewriteHasNoMoreNodesThanItsPattern) {
    const law_book laws = sut.make_laws();
    for (size_t index = 0; index < laws.nongrowing.size(); ++index)
        EXPECT_LE(count_nodes(laws.nongrowing[index].rewrite), count_nodes(laws.nongrowing[index].pattern))
            << "law " << index;
}

TEST_F(BooleanLawMakerTest, EveryGrowingRewriteHasMoreNodesThanItsPattern) {
    const law_book laws = sut.make_laws();
    for (size_t index = 0; index < laws.growing.size(); ++index)
        EXPECT_GT(count_nodes(laws.growing[index].rewrite), count_nodes(laws.growing[index].pattern))
            << "law " << index;
}

TEST_F(BooleanLawMakerTest, RemovesADoubleNegationWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(not_definition, {call(not_definition, {x})}), x));
}

TEST_F(BooleanLawMakerTest, AddsADoubleNegationByGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.growing, x, call(not_definition, {call(not_definition, {x})})));
}

TEST_F(BooleanLawMakerTest, PullsTwoNegationsOutUnderOneWithoutGrowingBothWays) {
    const law_book laws = sut.make_laws();
    const term not_x = call(not_definition, {x});
    const term not_y = call(not_definition, {y});
    EXPECT_TRUE(holds_law(laws.nongrowing, call(and_definition, {not_x, not_y}),
                          call(not_definition, {call(or_definition, {x, y})})));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(or_definition, {not_x, not_y}),
                          call(not_definition, {call(and_definition, {x, y})})));
}

TEST_F(BooleanLawMakerTest, PushesOneNegationInAsTwoByGrowingBothWays) {
    const law_book laws = sut.make_laws();
    const term not_x = call(not_definition, {x});
    const term not_y = call(not_definition, {y});
    EXPECT_TRUE(holds_law(laws.growing, call(not_definition, {call(or_definition, {x, y})}),
                          call(and_definition, {not_x, not_y})));
    EXPECT_TRUE(holds_law(laws.growing, call(not_definition, {call(and_definition, {x, y})}),
                          call(or_definition, {not_x, not_y})));
}

TEST_F(BooleanLawMakerTest, DistributesByGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.growing, call(and_definition, {x, call(or_definition, {y, z})}),
                          call(or_definition, {call(and_definition, {x, y}), call(and_definition, {x, z})})));
    EXPECT_TRUE(holds_law(laws.growing, call(or_definition, {x, call(and_definition, {y, z})}),
                          call(and_definition, {call(or_definition, {x, y}), call(or_definition, {x, z})})));
}

TEST_F(BooleanLawMakerTest, FactorsWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing,
                          call(or_definition, {call(and_definition, {x, y}), call(and_definition, {x, z})}),
                          call(and_definition, {x, call(or_definition, {y, z})})));
    EXPECT_TRUE(holds_law(laws.nongrowing,
                          call(and_definition, {call(or_definition, {x, y}), call(or_definition, {x, z})}),
                          call(or_definition, {x, call(and_definition, {y, z})})));
}

TEST_F(BooleanLawMakerTest, RemovesAComplementWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(and_definition, {x, call(not_definition, {x})}), no));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(or_definition, {x, call(not_definition, {x})}), yes));
}

TEST_F(BooleanLawMakerTest, NegatesConstantsWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(not_definition, {yes}), no));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(not_definition, {no}), yes));
}

TEST_F(BooleanLawMakerTest, CommutesWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(and_definition, {x, y}), call(and_definition, {y, x})));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(or_definition, {x, y}), call(or_definition, {y, x})));
}

TEST_F(BooleanLawMakerTest, CancelsAnExclusiveOrWithItselfToFalseWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {x, x}), no));
    EXPECT_FALSE(holds_law(laws.growing, call(xor_definition, {x, x}), no));
}

TEST_F(BooleanLawMakerTest, TurnsAnExclusiveOrWithItsNegationIntoTrueOnEitherSideWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {x, not_x}), yes));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {not_x, x}), yes));
    EXPECT_FALSE(holds_law(laws.growing, call(xor_definition, {x, not_x}), yes));
    EXPECT_FALSE(holds_law(laws.growing, call(xor_definition, {not_x, x}), yes));
}

TEST_F(BooleanLawMakerTest, DropsAnExclusiveOrWithFalseOnEitherSideWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {x, no}), x));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {no, x}), x));
}

TEST_F(BooleanLawMakerTest, TurnsAnExclusiveOrWithTrueOnEitherSideIntoANegationWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {x, yes}), not_x));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {yes, x}), not_x));
}

TEST_F(BooleanLawMakerTest, AddsAnExclusiveOrWithFalseByGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.growing, x, call(xor_definition, {x, no})));
    EXPECT_FALSE(holds_law(laws.nongrowing, x, call(xor_definition, {x, no})));
}

TEST_F(BooleanLawMakerTest, CancelsTwoNegationsUnderAnExclusiveOrWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {not_x, not_y}), x_xor_y));
    EXPECT_FALSE(holds_law(laws.growing, call(xor_definition, {not_x, not_y}), x_xor_y));
}

TEST_F(BooleanLawMakerTest, NegatesBothArgumentsOfAnExclusiveOrByGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.growing, x_xor_y, call(xor_definition, {not_x, not_y})));
    EXPECT_FALSE(holds_law(laws.nongrowing, x_xor_y, call(xor_definition, {not_x, not_y})));
}

TEST_F(BooleanLawMakerTest, MovesANegationIntoAndOutOfAnExclusiveOrWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, call(not_definition, {x_xor_y}), call(xor_definition, {not_x, y})));
    EXPECT_TRUE(holds_law(laws.nongrowing, call(xor_definition, {not_x, y}), call(not_definition, {x_xor_y})));
}

TEST_F(BooleanLawMakerTest, FoldsTheSpellingOfExclusiveOrIntoItWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, xor_spelled, x_xor_y));
    EXPECT_FALSE(holds_law(laws.growing, xor_spelled, x_xor_y));
}

TEST_F(BooleanLawMakerTest, FoldsTheSpellingOfItsNegationIntoANegatedExclusiveOrWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, xnor_spelled, call(not_definition, {x_xor_y})));
    EXPECT_FALSE(holds_law(laws.growing, xnor_spelled, call(not_definition, {x_xor_y})));
}

TEST_F(BooleanLawMakerTest, SpellsOutExclusiveOrByGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.growing, x_xor_y, xor_spelled));
    EXPECT_FALSE(holds_law(laws.nongrowing, x_xor_y, xor_spelled));
}

TEST_F(BooleanLawMakerTest, CommutesAnExclusiveOrWithoutGrowing) {
    const law_book laws = sut.make_laws();
    EXPECT_TRUE(holds_law(laws.nongrowing, x_xor_y, call(xor_definition, {y, x})));
}

TEST_F(BooleanLawMakerTest, ReassociatesAnExclusiveOrBothWaysWithoutGrowing) {
    const law_book laws = sut.make_laws();
    const term left_nested = call(xor_definition, {x_xor_y, z});
    const term right_nested = call(xor_definition, {x, call(xor_definition, {y, z})});
    EXPECT_TRUE(holds_law(laws.nongrowing, right_nested, left_nested));
    EXPECT_TRUE(holds_law(laws.nongrowing, left_nested, right_nested));
}
