#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/example_transposer.hpp"
#include "value_objects/bit_column.hpp"

namespace {

// Four examples of three inputs, no two rows alike and no two columns alike, and `transposed` their columns: the same
// pair the column transposer's test turns back the other way.
struct ExampleTransposerTest : public ::testing::Test {
    example_transposer sut;

    std::vector<example> examples{example{.inputs = {true, false, false}, .output = false},
                                  example{.inputs = {false, true, false}, .output = true},
                                  example{.inputs = {true, true, true}, .output = true},
                                  example{.inputs = {false, false, true}, .output = false}};
    example_columns transposed{
        .inputs = columns{.row_count = 4,
                          .bits = {bit_column::pack({true, false, true, false}),
                                   bit_column::pack({false, true, true, false}),
                                   bit_column::pack({false, false, true, true})}},
        .output = bit_column::pack({false, true, true, false})};
};

}

TEST_F(ExampleTransposerTest, NoExamplesGiveNoRowsNoColumnsAndNoOutput) {
    EXPECT_EQ(sut.transpose_examples({}),
              (example_columns{.inputs = columns{.row_count = 0, .bits = {}}, .output = {}}));
}

TEST_F(ExampleTransposerTest, OneExampleGivesAColumnOfOneBitPerInputAndItsOutput) {
    const std::vector<example> one{example{.inputs = {false, true}, .output = true}};
    EXPECT_EQ(sut.transpose_examples(one),
              (example_columns{
                  .inputs = columns{.row_count = 1, .bits = {bit_column::pack({false}), bit_column::pack({true})}},
                  .output = bit_column::pack({true})}));
}

TEST_F(ExampleTransposerTest, ManyExamplesGiveEachInputsColumnAndTheOutputsInOrder) {
    EXPECT_EQ(sut.transpose_examples(examples), transposed);
}

TEST_F(ExampleTransposerTest, ReorderingTheExamplesReordersEveryColumnAlike) {
    const std::vector<example> reversed{examples[3], examples[2], examples[1], examples[0]};
    EXPECT_EQ(sut.transpose_examples(reversed),
              (example_columns{.inputs = columns{.row_count = 4,
                                                 .bits = {bit_column::pack({false, true, false, true}),
                                                          bit_column::pack({false, true, true, false}),
                                                          bit_column::pack({true, true, false, false})}},
                               .output = bit_column::pack({false, true, true, false})}));
}

TEST_F(ExampleTransposerTest, ExamplesWithNoInputsStillCountTheirRows) {
    const std::vector<example> constant{example{.inputs = {}, .output = true},
                                        example{.inputs = {}, .output = false},
                                        example{.inputs = {}, .output = false}};
    EXPECT_EQ(sut.transpose_examples(constant),
              (example_columns{.inputs = columns{.row_count = 3, .bits = {}},
                               .output = bit_column::pack({true, false, false})}));
}

TEST_F(ExampleTransposerTest, ManyInputsEachGetTheirOwnColumn) {
    const std::vector<example> wide{
        example{.inputs = {true, false, false, false, false, false, false, true}, .output = true},
        example{.inputs = {false, false, false, true, false, false, false, false}, .output = false}};
    const example_columns made = sut.transpose_examples(wide);
    ASSERT_EQ(made.inputs.bits.size(), 8u);
    EXPECT_EQ(made.inputs.row_count, 2u);
    for (size_t input = 0; input < 8; ++input)
        EXPECT_EQ(made.inputs.bits[input], bit_column::pack({wide[0].inputs[input], wide[1].inputs[input]}))
            << "input " << input;
    EXPECT_EQ(made.output, bit_column::pack({true, false}));
}

TEST_F(ExampleTransposerTest, AnExampleWithFewerInputsThanTheFirstThrowsInDebug) {
    const std::vector<example> ragged{example{.inputs = {true, false}, .output = true},
                                      example{.inputs = {true}, .output = true}};
    EXPECT_THROW(sut.transpose_examples(ragged), std::logic_error);
}
