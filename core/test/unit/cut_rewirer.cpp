#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cut_rewirer.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using bits_t = std::vector<bool>;

// An expression of two parameters, evaluated twice: on three rows, then on two. Nodes 4, 5 and 6 lie outside the cut
// rooted at 2 (3 inside it, 4 on its frontier), each with its own bits in each evaluation. The cut reads its
// arguments, so it sees node 4 then both arguments.
struct CutRewirerTest : public ::testing::Test {
    cut_rewirer sut;

    expression model{.parameter_count = 2, .roots = {1}, .nodes = {}};
    std::unique_ptr<evaluation> first = make_evaluation(
        {{true, false, true}, {false, false, true}},
        {{true, true, false}, {false, true, true}, {true, false, false}});
    std::unique_ptr<evaluation> second = make_evaluation(
        {{false, true}, {true, true}},
        {{false, false}, {true, false}, {false, true}});
    record first_owner{.outputs = bit_column::fill(3, false), .steps = 0, .evaluations = {}};
    record second_owner{.outputs = bit_column::fill(2, false), .steps = 0, .evaluations = {}};
    example_columns first_seen{
        .inputs = columns{.row_count = 3,
                          .bits = {bit_column::pack({true, true, false}), bit_column::pack({true, false, true}),
                                   bit_column::pack({false, false, true})}},
        .output = bit_column::pack({false, true, true})};
    example_columns second_seen{
        .inputs = columns{.row_count = 2,
                          .bits = {bit_column::pack({false, false}), bit_column::pack({false, true}),
                                   bit_column::pack({true, true})}},
        .output = bit_column::pack({true, false})};
    traced_cut traced{.cut = cut{.expression = &model, .root = 2, .frontier = {4}},
                      .region = cut_region{.interior = {2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 3},
                      .rows = {cut_row{.evaluation = first.get(), .trace_record = &first_owner, .seen = first_seen,
                                       .interior_steps = 7},
                               cut_row{.evaluation = second.get(), .trace_record = &second_owner,
                                       .seen = second_seen, .interior_steps = 9}}};

    // Records 4, 5 and 6 give `nodes` in order; the arguments are `arguments`.
    static std::unique_ptr<evaluation> make_evaluation(const std::vector<bits_t>& arguments,
                                                       const std::vector<bits_t>& nodes) {
        std::vector<bit_column> argument_bits;
        for (const bits_t& argument : arguments) argument_bits.push_back(bit_column::pack(argument));
        std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
            evaluation{.expression = nullptr,
                       .arguments = columns{.row_count = nodes.front().size(), .bits = argument_bits},
                       .records = {},
                       .owners = {}});
        for (size_t place = 0; place < nodes.size(); ++place)
            made->records.emplace(4 + place,
                                  record{.outputs = bit_column::pack(nodes[place]), .steps = 0, .evaluations = {}});
        return made;
    }
    static std::vector<bit_column> pack_all(const std::vector<bits_t>& all) {
        std::vector<bit_column> packed;
        for (const bits_t& bits : all) packed.push_back(bit_column::pack(bits));
        return packed;
    }
};

}

TEST_F(CutRewirerTest, TheEdgesAreTheWiresInTheirOrder) {
    EXPECT_EQ(sut.rewire_cut(traced, {6, 5}).region.edges, (std::vector<node_id>{6, 5}));
}

TEST_F(CutRewirerTest, TheSignatureTakesTheWiresThenTheExpressionsArguments) {
    EXPECT_EQ(sut.rewire_cut(traced, {6, 5}).signature, function_signature{.parameter_count = 4});
}

TEST_F(CutRewirerTest, ACutThatDoesNotReadTheArgumentsTakesTheWiresAlone) {
    traced.region.reads_arguments = false;
    EXPECT_EQ(sut.rewire_cut(traced, {6, 5}).signature, function_signature{.parameter_count = 2});
}

TEST_F(CutRewirerTest, NoWiresTakeOnlyTheArgumentsOfACutThatReadsThem) {
    EXPECT_EQ(sut.rewire_cut(traced, {}).signature, function_signature{.parameter_count = 2});
}

TEST_F(CutRewirerTest, NoWiresTakeNothingInACutThatDoesNotReadTheArguments) {
    traced.region.reads_arguments = false;
    const traced_cut rewired = sut.rewire_cut(traced, {});
    EXPECT_EQ(rewired.signature, function_signature{.parameter_count = 0});
    EXPECT_TRUE(rewired.region.edges.empty());
    EXPECT_TRUE(rewired.rows[0].seen.inputs.bits.empty());
    EXPECT_TRUE(rewired.rows[1].seen.inputs.bits.empty());
}

TEST_F(CutRewirerTest, EachRowSeesTheWiresFromItsOwnEvaluationThenItsArguments) {
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    ASSERT_EQ(rewired.rows.size(), 2u);
    EXPECT_EQ(rewired.rows[0].seen.inputs.bits,
              pack_all({{true, false, false}, {false, true, true}, {true, false, true}, {false, false, true}}));
    EXPECT_EQ(rewired.rows[1].seen.inputs.bits,
              pack_all({{false, true}, {true, false}, {false, true}, {true, true}}));
}

TEST_F(CutRewirerTest, EachRowSeesTheWiresAloneWhenTheCutDoesNotReadTheArguments) {
    traced.region.reads_arguments = false;
    const traced_cut rewired = sut.rewire_cut(traced, {5});
    EXPECT_EQ(rewired.rows[0].seen.inputs.bits, pack_all({{false, true, true}}));
    EXPECT_EQ(rewired.rows[1].seen.inputs.bits, pack_all({{true, false}}));
}

TEST_F(CutRewirerTest, AWireNamedTwiceIsSeenTwice) {
    traced.region.reads_arguments = false;
    const traced_cut rewired = sut.rewire_cut(traced, {4, 4});
    EXPECT_EQ(rewired.signature, function_signature{.parameter_count = 2});
    EXPECT_EQ(rewired.rows[0].seen.inputs.bits, pack_all({{true, true, false}, {true, true, false}}));
}

TEST_F(CutRewirerTest, TheRowsCountIsKept) {
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    EXPECT_EQ(rewired.rows[0].seen.inputs.row_count, 3u);
    EXPECT_EQ(rewired.rows[1].seen.inputs.row_count, 2u);
}

TEST_F(CutRewirerTest, WhatEachRowGaveIsKept) {
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    EXPECT_EQ(rewired.rows[0].seen.output, first_seen.output);
    EXPECT_EQ(rewired.rows[1].seen.output, second_seen.output);
}

TEST_F(CutRewirerTest, EachRowKeepsItsEvaluationTraceRecordAndInteriorSteps) {
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    EXPECT_EQ(rewired.rows[0].evaluation, first.get());
    EXPECT_EQ(rewired.rows[0].trace_record, &first_owner);
    EXPECT_EQ(rewired.rows[0].interior_steps, 7u);
    EXPECT_EQ(rewired.rows[1].evaluation, second.get());
    EXPECT_EQ(rewired.rows[1].trace_record, &second_owner);
    EXPECT_EQ(rewired.rows[1].interior_steps, 9u);
}

TEST_F(CutRewirerTest, TheCutItselfIsKept) {
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    EXPECT_EQ(rewired.cut, traced.cut);
}

TEST_F(CutRewirerTest, TheInteriorAndWhetherTheArgumentsAreReadAreKept) {
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    EXPECT_EQ(rewired.region.interior, (std::vector<node_id>{2, 3}));
    EXPECT_TRUE(rewired.region.reads_arguments);
}

TEST_F(CutRewirerTest, RewiringToTheSameEdgesSeesWhatTheCutSaw) {
    const traced_cut rewired = sut.rewire_cut(traced, {4});
    EXPECT_EQ(rewired.signature, traced.signature);
    EXPECT_EQ(rewired.rows[0].seen, first_seen);
    EXPECT_EQ(rewired.rows[1].seen, second_seen);
}

TEST_F(CutRewirerTest, TheTracedCutRewiredIsLeftAsItWas) {
    sut.rewire_cut(traced, {6, 5});
    EXPECT_EQ(traced.region.edges, (std::vector<node_id>{4}));
    EXPECT_EQ(traced.signature, function_signature{.parameter_count = 3});
    EXPECT_EQ(traced.rows[0].seen, first_seen);
    EXPECT_EQ(traced.rows[1].seen, second_seen);
}

TEST_F(CutRewirerTest, ACutWithNoRowsIsRewiredWithNone) {
    traced.rows.clear();
    const traced_cut rewired = sut.rewire_cut(traced, {6, 5});
    EXPECT_TRUE(rewired.rows.empty());
    EXPECT_EQ(rewired.signature, function_signature{.parameter_count = 4});
}
