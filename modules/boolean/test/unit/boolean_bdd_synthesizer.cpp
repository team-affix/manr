#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "synthesizers/boolean_bdd_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;

struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&));
};

struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>));
};

struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using test_bdd_synthesizer_t =
    boolean_bdd_synthesizer<NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// Every term written is appended to `written`, in order; the definition made is `made`.
struct BooleanBddSynthesizerTest : public ::testing::Test {
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_definition = make_primitive("and", 2);
    definition_t or_definition = make_primitive("or", 2);
    definition_t not_definition = make_primitive("not", 1);
    definition_t true_definition = make_primitive("true", 0);
    definition_t false_definition = make_primitive("false", 0);

    test_bdd_synthesizer_t sut{write_terms,    make_definition, make_name,       and_definition,
                               or_definition,  not_definition,  true_definition, false_definition};

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_primitive("made", 0);
    std::vector<term> written;

    void SetUp() override {
        ON_CALL(make_name, make_name()).WillByDefault(Return("f1"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written.insert(written.end(), terms.begin(), terms.end());
                return expression_written;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }

    // The bit one row of a column holds.
    static bool bit_at(const bit_column& column, size_t row) {
        return bit_reader{}.read_bit(column, row);
    }

    static bit_column and_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) && bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column or_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) || bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column not_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = !bit_at(arguments.bits[0], row);
        return bit_column::pack(given);
    }

    static bit_column true_rows(record&, size_t&, const columns& arguments) {
        return bit_column::fill(arguments.row_count, true);
    }

    static bit_column false_rows(record&, size_t&, const columns& arguments) {
        return bit_column::fill(arguments.row_count, false);
    }

    static definition_t make_primitive(const char* name, size_t parameter_count) {
        function_definition::callable_t callable;
        const std::string spelled = name;
        if (spelled == "and") callable = &and_rows;
        if (spelled == "or") callable = &or_rows;
        if (spelled == "not") callable = &not_rows;
        if (spelled == "true") callable = &true_rows;
        if (spelled == "false" || spelled == "made") callable = &false_rows;
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = callable, .expression = nullptr});
    }

    // The bits a tree gives on every row of some inputs, all the rows at once.
    static bit_column evaluate(const term& evaluated, const columns& inputs) {
        if (const term::param* param = std::get_if<term::param>(&evaluated.content)) return inputs.bits[param->index];
        const term::call& call = std::get<term::call>(evaluated.content);
        columns arguments{.row_count = inputs.row_count, .bits = {}};
        for (const term& child : call.children)
            arguments.bits.push_back(evaluate(child, inputs));
        record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = 1000;
        return call.definition->callable(scratch, remaining_steps, arguments);
    }

    // The rows' inputs, by column.
    static columns inputs_of(const std::vector<example>& rows) {
        const size_t input_count = rows.empty() ? 0 : rows.front().inputs.size();
        std::vector<std::vector<bool>> bits(input_count, std::vector<bool>(rows.size()));
        for (size_t row = 0; row < rows.size(); ++row)
            for (size_t input = 0; input < input_count; ++input)
                bits[input][row] = rows[row].inputs[input];
        columns made{.row_count = rows.size(), .bits = {}};
        for (const std::vector<bool>& column : bits)
            made.bits.push_back(bit_column::pack(column));
        return made;
    }

    // The rows' outputs, one per row.
    static bit_column outputs_of(const std::vector<example>& rows) {
        std::vector<bool> outputs;
        for (const example& row : rows)
            outputs.push_back(row.output);
        return bit_column::pack(outputs);
    }

    static bool is_param(const term& checked, size_t index) {
        const term::param* param = std::get_if<term::param>(&checked.content);
        return param != nullptr && param->index == index;
    }

    static const term::call* as_call(const term& checked) {
        return std::get_if<term::call>(&checked.content);
    }

    static size_t count_nodes(const term& counted) {
        const term::call* call = std::get_if<term::call>(&counted.content);
        if (call == nullptr) return 1;
        size_t nodes = 1;
        for (const term& child : call->children)
            nodes += count_nodes(child);
        return nodes;
    }

    // Every row of a truth table over `input_count` bits, its output given by `target`.
    template<typename ITarget>
    static std::vector<example> make_table(size_t input_count, ITarget target) {
        std::vector<example> rows;
        for (uint64_t number = 0; number < (uint64_t{1} << input_count); ++number) {
            std::vector<bool> inputs;
            for (size_t bit = 0; bit < input_count; ++bit)
                inputs.push_back(((number >> bit) & 1) == 1);
            rows.push_back(example{.inputs = inputs, .output = target(inputs)});
        }
        return rows;
    }

    // Trees were written, and each gives every row's output.
    void expect_fits(const std::vector<example>& rows) {
        ASSERT_FALSE(written.empty());
        for (const term& tree : written)
            EXPECT_EQ(evaluate(tree, inputs_of(rows)), outputs_of(rows));
    }

    size_t count_smallest() const {
        size_t smallest = count_nodes(written.at(0));
        for (const term& tree : written)
            smallest = std::min(smallest, count_nodes(tree));
        return smallest;
    }

    // Whether two trees are the same: the same params and the same definitions, called on the same children.
    static bool same_tree(const term& left, const term& right) {
        const term::param* left_param = std::get_if<term::param>(&left.content);
        const term::param* right_param = std::get_if<term::param>(&right.content);
        if (left_param != nullptr || right_param != nullptr)
            return left_param != nullptr && right_param != nullptr && left_param->index == right_param->index;
        const term::call& left_call = std::get<term::call>(left.content);
        const term::call& right_call = std::get<term::call>(right.content);
        if (left_call.definition != right_call.definition) return false;
        if (left_call.children.size() != right_call.children.size()) return false;
        for (size_t child = 0; child < left_call.children.size(); ++child)
            if (!same_tree(left_call.children[child], right_call.children[child])) return false;
        return true;
    }

    // The synthesizer as it was before its rows were packed, reading each row's bits one at a time: the reference the
    // packed one must agree with, tree for tree.
    std::vector<term> synthesize_by_reference(size_t input_count, const std::vector<example>& rows) const {
        std::vector<const example*> pointed;
        for (const example& row : rows)
            pointed.push_back(&row);
        std::vector<term> trees;
        for (size_t input = 0; input < input_count; ++input) {
            bool high_seen = false;
            bool low_seen = false;
            bool true_seen = false;
            bool false_seen = false;
            for (const example* const row : pointed) {
                (row->inputs[input] ? high_seen : low_seen) = true;
                (row->output ? true_seen : false_seen) = true;
            }
            if (!(high_seen && low_seen && true_seen && false_seen)) continue;
            trees.push_back(split_by_reference(pointed, input, input_count));
        }
        if (trees.empty()) trees.push_back(build_by_reference(pointed, 0));
        return trees;
    }

    term split_by_reference(const std::vector<const example*>& rows, size_t input, size_t input_count) const {
        std::vector<const example*> high;
        std::vector<const example*> low;
        for (const example* const row : rows)
            (row->inputs[input] ? high : low).push_back(row);
        return join_by_reference(input, build_by_reference(high, input_count), build_by_reference(low, input_count));
    }

    term build_by_reference(const std::vector<const example*>& rows, size_t input_count) const {
        size_t ones = 0;
        for (const example* const row : rows)
            ones += row->output ? 1 : 0;
        const bool agree = ones == 0 || ones == rows.size();
        if (agree || input_count == 0) {
            const bool value = ones * 2 > rows.size();
            return term{.content = term::call{.definition = value ? true_definition : false_definition,
                                              .children = {}}};
        }
        size_t best_input = input_count;
        double best_entropy = 0.0;
        for (size_t input = 0; input < input_count; ++input) {
            size_t counts[2][2] = {{0, 0}, {0, 0}};
            for (const example* const row : rows) {
                ++counts[row->inputs[input]][0];
                counts[row->inputs[input]][1] += row->output ? 1 : 0;
            }
            if (counts[0][0] == 0 || counts[1][0] == 0) continue;
            double entropy = 0.0;
            for (const auto& side : counts) {
                const double share_one = static_cast<double>(side[1]) / static_cast<double>(side[0]);
                for (const double share : {share_one, 1.0 - share_one})
                    if (share > 0.0) entropy -= static_cast<double>(side[0]) * share * std::log2(share);
            }
            if (best_input != input_count && !(entropy < best_entropy)) continue;
            best_input = input;
            best_entropy = entropy;
        }
        if (best_input == input_count) return build_by_reference(rows, 0);
        return split_by_reference(rows, best_input, input_count);
    }

    term join_by_reference(size_t input, term high, term low) const {
        const term tested{.content = term::param{.index = input}};
        const term negated{.content = term::call{.definition = not_definition, .children = {tested}}};
        const auto constant = [this](const term& built, bool value) {
            const term::call* call = std::get_if<term::call>(&built.content);
            return call != nullptr && call->definition == (value ? true_definition : false_definition);
        };
        const bool high_true = constant(high, true);
        const bool high_false = constant(high, false);
        const bool low_true = constant(low, true);
        const bool low_false = constant(low, false);
        if (high_true && low_false) return tested;
        if (high_false && low_true) return negated;
        if (high_true) return term{.content = term::call{.definition = or_definition, .children = {tested, low}}};
        if (high_false) return term{.content = term::call{.definition = and_definition, .children = {negated, low}}};
        if (low_true) return term{.content = term::call{.definition = or_definition, .children = {negated, high}}};
        if (low_false) return term{.content = term::call{.definition = and_definition, .children = {tested, high}}};
        term high_branch{.content = term::call{.definition = and_definition, .children = {tested, std::move(high)}}};
        term low_branch{.content = term::call{.definition = and_definition, .children = {negated, std::move(low)}}};
        return term{.content = term::call{.definition = or_definition,
                                          .children = {std::move(high_branch), std::move(low_branch)}}};
    }

    // Random rows over `input_count` inputs: some inputs held constant, some rows repeated (with their output, or
    // with it flipped), and outputs either random or a random input's value with some noise.
    static std::vector<example> make_random_rows(std::mt19937_64& random, size_t input_count, size_t row_count) {
        std::vector<int> fixed(input_count, -1);
        for (size_t input = 0; input < input_count; ++input)
            if (random() % 5 == 0) fixed[input] = static_cast<int>(random() % 2);
        const bool copying = input_count > 0 && random() % 2 == 0;
        const size_t copied = input_count == 0 ? 0 : random() % input_count;
        std::vector<example> rows;
        for (size_t row = 0; row < row_count; ++row) {
            const bool repeating = !rows.empty() && random() % 6 == 0;
            if (repeating) {
                example repeated = rows[random() % rows.size()];
                if (random() % 3 == 0) repeated.output = !repeated.output;
                rows.push_back(repeated);
                continue;
            }
            std::vector<bool> inputs(input_count);
            for (size_t input = 0; input < input_count; ++input)
                inputs[input] = fixed[input] >= 0 ? fixed[input] == 1 : random() % 2 == 0;
            const bool noisy = random() % 8 == 0;
            const bool output = copying && !noisy ? static_cast<bool>(inputs[copied]) : random() % 2 == 0;
            rows.push_back(example{.inputs = inputs, .output = output});
        }
        return rows;
    }

    // Synthesizes the rows and expects the very trees the reference makes, in its order.
    void expect_reference_trees(size_t input_count, const std::vector<example>& rows) {
        written.clear();
        sut.synthesize(function_signature{.parameter_count = input_count}, rows);
        const std::vector<term> expected = synthesize_by_reference(input_count, rows);
        ASSERT_EQ(written.size(), expected.size()) << input_count << " inputs, " << rows.size() << " rows";
        for (size_t tree = 0; tree < expected.size(); ++tree)
            EXPECT_TRUE(same_tree(written[tree], expected[tree]))
                << "tree " << tree << " of " << input_count << " inputs, " << rows.size() << " rows";
    }

    // Whether a tree's first test is the input: `x`, `not x`, or either as the first child, down the first children.
    static bool tests_at_top(const term& tree, size_t input) {
        if (is_param(tree, input)) return true;
        const term::call* call = std::get_if<term::call>(&tree.content);
        if (call == nullptr || call->children.empty()) return false;
        return tests_at_top(call->children[0], input);
    }
};

}

TEST_F(BooleanBddSynthesizerTest, ReturnsTheDefinitionsMadeFromNewNamesAndTheWrittenExpressions) {
    // Only input 0 splits the rows, so one tree.
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f1"), expression_written)).WillOnce(Return(made));
    const std::vector<definition_t> synthesized =
        sut.synthesize(function_signature{.parameter_count = 2},
                       {example{.inputs = {true, false}, .output = true},
                        example{.inputs = {false, false}, .output = false}});
    EXPECT_EQ(synthesized, (std::vector<definition_t>{made}));
}

TEST_F(BooleanBddSynthesizerTest, ProposesOneTreeForEachInputThatSplitsTheRowsWithThatInputAtTheTop) {
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return (in[0] && in[1]) || in[2];
    });
    const std::vector<definition_t> synthesized = sut.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(synthesized.size(), 3u);
    expect_fits(rows);
    ASSERT_EQ(written.size(), 3u);
    for (size_t input = 0; input < 3; ++input)
        EXPECT_TRUE(tests_at_top(written[input], input)) << input;
}

TEST_F(BooleanBddSynthesizerTest, GivesFalseWhenThereAreNoRows) {
    sut.synthesize(function_signature{.parameter_count = 1}, {});
    ASSERT_EQ(written.size(), 1u);
    ASSERT_NE(as_call(written[0]), nullptr);
    EXPECT_EQ(as_call(written[0])->definition, false_definition);
}

TEST_F(BooleanBddSynthesizerTest, GivesTrueWhenEveryRowIsTrue) {
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {true, false}, .output = true},
                    example{.inputs = {false, true}, .output = true}});
    ASSERT_EQ(written.size(), 1u);
    ASSERT_NE(as_call(written[0]), nullptr);
    EXPECT_EQ(as_call(written[0])->definition, true_definition);
}

TEST_F(BooleanBddSynthesizerTest, GivesAnInputAloneWhenTheRowsCopyIt) {
    sut.synthesize(function_signature{.parameter_count = 2}, make_table(2, [](const std::vector<bool>& in) {
                       return static_cast<bool>(in[1]);
                   }));
    ASSERT_EQ(written.size(), 2u);
    EXPECT_TRUE(is_param(written[1], 1));
}

TEST_F(BooleanBddSynthesizerTest, GivesANegatedInputWhenTheRowsInvertIt) {
    sut.synthesize(function_signature{.parameter_count = 1}, make_table(1, [](const std::vector<bool>& in) {
                       return !in[0];
                   }));
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, not_definition);
    ASSERT_EQ(call->children.size(), 1u);
    EXPECT_TRUE(is_param(call->children[0], 0));
}

TEST_F(BooleanBddSynthesizerTest, FoldsAFalseSideIntoAnAnd) {
    sut.synthesize(function_signature{.parameter_count = 2}, make_table(2, [](const std::vector<bool>& in) {
                       return in[0] && in[1];
                   }));
    ASSERT_EQ(written.size(), 2u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, and_definition);
    EXPECT_EQ(count_nodes(written[0]), 3u);
}

TEST_F(BooleanBddSynthesizerTest, FoldsATrueSideIntoAnOr) {
    sut.synthesize(function_signature{.parameter_count = 2}, make_table(2, [](const std::vector<bool>& in) {
                       return in[0] || in[1];
                   }));
    ASSERT_EQ(written.size(), 2u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, or_definition);
    EXPECT_EQ(count_nodes(written[0]), 3u);
}

TEST_F(BooleanBddSynthesizerTest, BelowTheTopSplitsOnTheInputThatTellsTheOutputsApartBest) {
    // Under input 0 the output is input 1, or input 2 when input 1 is false: on the high side input 1 alone decides.
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return in[0] && in[1];
    });
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_fits(rows);
    // With input 0 at the top: and(x0, x1), never testing input 2.
    EXPECT_EQ(count_nodes(written[0]), 3u);
}

TEST_F(BooleanBddSynthesizerTest, NeverTestsAnInputOnWhichEveryRowAgrees) {
    // Input 0 is true in every row, so the other side is unseen: the tree is input 1 alone.
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {true, false}, .output = false},
                    example{.inputs = {true, true}, .output = true}});
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_param(written[0], 1));
}

TEST_F(BooleanBddSynthesizerTest, GivesTheLikelierOutputForRowsThatDisagreeOnEqualInputs) {
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {true}, .output = true},
                    example{.inputs = {true}, .output = true},
                    example{.inputs = {true}, .output = false}});
    ASSERT_EQ(written.size(), 1u);
    ASSERT_NE(as_call(written[0]), nullptr);
    EXPECT_EQ(as_call(written[0])->definition, true_definition);
}

TEST_F(BooleanBddSynthesizerTest, FitsParityOfThree) {
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return (in[0] != in[1]) != in[2];
    });
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_fits(rows);
}

TEST_F(BooleanBddSynthesizerTest, FitsAMultiplexerWithATreeSmallerThanItsTruthTable) {
    // Input 0 selects input 1 or input 2.
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return in[0] ? static_cast<bool>(in[1]) : static_cast<bool>(in[2]);
    });
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_fits(rows);
    // Input 0 at the top: or(and(x0, x1), and(not x0, x2)).
    EXPECT_EQ(count_nodes(written[0]), 8u);
    EXPECT_EQ(count_smallest(), 8u);
}

TEST_F(BooleanBddSynthesizerTest, FitsAPartialTable) {
    const std::vector<example> rows{example{.inputs = {true, false, true, false}, .output = true},
                                    example{.inputs = {false, false, true, true}, .output = false},
                                    example{.inputs = {true, true, false, false}, .output = false},
                                    example{.inputs = {false, true, true, true}, .output = true},
                                    example{.inputs = {true, true, true, true}, .output = true}};
    sut.synthesize(function_signature{.parameter_count = 4}, rows);
    expect_fits(rows);
}

TEST_F(BooleanBddSynthesizerTest, MakesTheReferencesTreesOnManyRandomRowSets) {
    std::mt19937_64 random(20261218);
    const std::vector<size_t> input_counts{0, 1, 2, 3, 5, 8, 13, 31, 40, 63, 64, 65, 70, 128, 130};
    for (size_t trial = 0; trial < 600; ++trial) {
        const size_t input_count = input_counts[trial % input_counts.size()];
        const size_t row_count = random() % 160;
        expect_reference_trees(input_count, make_random_rows(random, input_count, row_count));
        if (HasFailure()) return;
    }
}

TEST_F(BooleanBddSynthesizerTest, MakesTheReferencesTreesOnLargeRowSetsWhoseCountsNeedManyPlanes) {
    std::mt19937_64 random(7);
    for (const size_t input_count : {40, 70}) {
        expect_reference_trees(input_count, make_random_rows(random, input_count, 5000));
        if (HasFailure()) return;
    }
}

TEST_F(BooleanBddSynthesizerTest, SplitsOnAnInputPastTheFirstWordOfSixtyFour) {
    // Only input 100 tells the outputs apart; every other input is false.
    std::vector<example> rows;
    for (size_t row = 0; row < 6; ++row) {
        std::vector<bool> inputs(130, false);
        inputs[100] = row % 2 == 1;
        rows.push_back(example{.inputs = inputs, .output = row % 2 == 1});
    }
    sut.synthesize(function_signature{.parameter_count = 130}, rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_param(written[0], 100));
}

TEST_F(BooleanBddSynthesizerTest, SplitsOnTheLastInputOfAFullWord) {
    // Input 63, the top bit of the first word, alone tells the outputs apart.
    std::vector<example> rows;
    for (size_t row = 0; row < 4; ++row) {
        std::vector<bool> inputs(64, true);
        inputs[63] = row < 2;
        rows.push_back(example{.inputs = inputs, .output = row >= 2});
    }
    sut.synthesize(function_signature{.parameter_count = 64}, rows);
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, not_definition);
    EXPECT_TRUE(is_param(call->children[0], 63));
}

TEST_F(BooleanBddSynthesizerTest, MakesTheReferencesTreesAroundTheRowsItsCountersHoldBeforeTheyAreEmptied) {
    // The counters hold 255 rows; every row sets input 0, so its count passes each boundary.
    std::mt19937_64 random(11);
    for (const size_t row_count : {254, 255, 256, 257, 510, 511, 765, 766}) {
        std::vector<example> rows = make_random_rows(random, 12, row_count);
        for (example& row : rows)
            row.inputs[0] = true;
        expect_reference_trees(12, rows);
        if (HasFailure()) return;
    }
}
