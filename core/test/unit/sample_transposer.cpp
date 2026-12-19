#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/sample_transposer.hpp"

namespace {

// Four samples of three inputs and two outputs, no two rows alike and no two columns alike, so a bit read from the
// wrong row or the wrong column shows.
struct SampleTransposerTest : public ::testing::Test {
    sample_transposer sut;

    std::vector<sample> samples{sample{.inputs = {true, false, false}, .outputs = {false, true}},
                                sample{.inputs = {false, true, false}, .outputs = {true, true}},
                                sample{.inputs = {true, true, true}, .outputs = {false, false}},
                                sample{.inputs = {false, false, true}, .outputs = {true, false}}};
};

}

TEST_F(SampleTransposerTest, NoSamplesGiveNoRowsAndNoColumns) {
    EXPECT_EQ(sut.transpose_samples({}),
              (sample_columns{.inputs = columns{.row_count = 0, .bits = {}},
                              .outputs = columns{.row_count = 0, .bits = {}}}));
}

TEST_F(SampleTransposerTest, OneSampleGivesAColumnOfOneBitPerInputAndPerOutput) {
    const std::vector<sample> one{sample{.inputs = {true, false}, .outputs = {false, true, true}}};
    EXPECT_EQ(sut.transpose_samples(one),
              (sample_columns{.inputs = columns{.row_count = 1, .bits = {bit_column::pack({true}),
                                                                         bit_column::pack({false})}},
                              .outputs = columns{.row_count = 1, .bits = {bit_column::pack({false}),
                                                                          bit_column::pack({true}),
                                                                          bit_column::pack({true})}}}));
}

TEST_F(SampleTransposerTest, EachInputsColumnHoldsThatInputOfEverySampleInOrder) {
    EXPECT_EQ(sut.transpose_samples(samples).inputs,
              (columns{.row_count = 4,
                       .bits = {bit_column::pack({true, false, true, false}),
                                bit_column::pack({false, true, true, false}),
                                bit_column::pack({false, false, true, true})}}));
}

TEST_F(SampleTransposerTest, EachOutputsColumnHoldsThatOutputOfEverySampleInOrder) {
    EXPECT_EQ(sut.transpose_samples(samples).outputs,
              (columns{.row_count = 4, .bits = {bit_column::pack({false, true, false, true}),
                                                bit_column::pack({true, true, false, false})}}));
}

TEST_F(SampleTransposerTest, ReorderingTheSamplesReordersEveryColumnAlike) {
    const std::vector<sample> reversed{samples[3], samples[2], samples[1], samples[0]};
    EXPECT_EQ(sut.transpose_samples(reversed),
              (sample_columns{.inputs = columns{.row_count = 4,
                                                .bits = {bit_column::pack({false, true, false, true}),
                                                         bit_column::pack({false, true, true, false}),
                                                         bit_column::pack({true, true, false, false})}},
                              .outputs = columns{.row_count = 4,
                                                 .bits = {bit_column::pack({true, false, true, false}),
                                                          bit_column::pack({false, false, true, true})}}}));
}

TEST_F(SampleTransposerTest, SamplesWithNoInputsStillCountTheirRows) {
    const std::vector<sample> constant{sample{.inputs = {}, .outputs = {true}},
                                       sample{.inputs = {}, .outputs = {false}},
                                       sample{.inputs = {}, .outputs = {true}}};
    EXPECT_EQ(sut.transpose_samples(constant),
              (sample_columns{.inputs = columns{.row_count = 3, .bits = {}},
                              .outputs = columns{.row_count = 3, .bits = {bit_column::pack({true, false, true})}}}));
}

TEST_F(SampleTransposerTest, SamplesWithNoOutputsStillCountTheirRows) {
    const std::vector<sample> unlabelled{sample{.inputs = {true}, .outputs = {}},
                                         sample{.inputs = {false}, .outputs = {}}};
    EXPECT_EQ(sut.transpose_samples(unlabelled),
              (sample_columns{.inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false})}},
                              .outputs = columns{.row_count = 2, .bits = {}}}));
}

TEST_F(SampleTransposerTest, ManyInputsEachGetTheirOwnColumn) {
    const std::vector<sample> wide{
        sample{.inputs = {true, false, false, false, false, false, false, true}, .outputs = {true}},
        sample{.inputs = {false, false, false, true, false, false, false, false}, .outputs = {false}}};
    const sample_columns made = sut.transpose_samples(wide);
    ASSERT_EQ(made.inputs.bits.size(), 8u);
    EXPECT_EQ(made.inputs.row_count, 2u);
    for (size_t input = 0; input < 8; ++input)
        EXPECT_EQ(made.inputs.bits[input], bit_column::pack({wide[0].inputs[input], wide[1].inputs[input]}))
            << "input " << input;
}

TEST_F(SampleTransposerTest, ASampleWithFewerInputsThanTheFirstThrowsInDebug) {
    const std::vector<sample> ragged{sample{.inputs = {true, false}, .outputs = {true}},
                                     sample{.inputs = {true}, .outputs = {true}}};
    EXPECT_THROW(sut.transpose_samples(ragged), std::logic_error);
}

TEST_F(SampleTransposerTest, ASampleWithMoreOutputsThanTheFirstThrowsInDebug) {
    const std::vector<sample> ragged{sample{.inputs = {true}, .outputs = {true}},
                                     sample{.inputs = {false}, .outputs = {true, false}}};
    EXPECT_THROW(sut.transpose_samples(ragged), std::logic_error);
}
