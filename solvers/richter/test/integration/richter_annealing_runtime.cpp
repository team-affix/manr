#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_annealing_runtime.hpp"

namespace {

// Truth tables over a few input bits, and a check that an annealing runtime fits them before and after searching. A
// cycle is short (5 moves hot, 15 cooling), so a search of 50 moves runs through more than two of them.
struct RichterAnnealingRuntimeIntegrationTest : public ::testing::Test {
    static constexpr uint64_t seed_value = 7;
    const richter_annealing_settings seed{
        .richter = richter_settings{.seed = seed_value,
                                    .law_permille = k_core_default_law_permille,
                                    .growing_law_permille = 200,
                                    .helper_permille = k_core_default_helper_permille,
                                    .temperature = 2.0,
                                    .max_enumerated = k_boolean_default_max_candidates,
                                    .max_enumerated_size = k_boolean_default_max_size,
                                    .max_fits = k_boolean_default_max_fits,
                                    .max_wirings = k_boolean_default_max_wirings,
                                    .random_terms = k_boolean_default_random_terms,
                                    .random_term_children_permille = 500,
                                    .cut_max_root_weight = 16,
                                    .cut_whole_subtree_permille = 50,
                                    .cut_stop_permille = 500,
                                    .cut_child_mean_permille = 1500,
                                    .cut_max_depth = 6,
                                    .budget = k_core_default_budget},
        .hot_temperature = 8.0,
        .hot_growing_law_permille = 500,
        .hot_moves = 5,
        .cooling_moves = 15,
        .decay_permille = 500};
    static constexpr size_t iterations = 50;

    static std::vector<bool> make_inputs(size_t bits, size_t input_count) {
        std::vector<bool> inputs;
        for (size_t index = 0; index < input_count; ++index)
            inputs.push_back(((bits >> index) & 1) != 0);
        return inputs;
    }

    static std::vector<sample> make_xor() {
        std::vector<sample> samples;
        for (size_t bits = 0; bits < 4; ++bits) {
            const std::vector<bool> inputs = make_inputs(bits, 2);
            samples.push_back(sample{.inputs = inputs, .outputs = {inputs[0] != inputs[1]}});
        }
        return samples;
    }

    static std::vector<sample> make_majority() {
        std::vector<sample> samples;
        for (size_t bits = 0; bits < 8; ++bits) {
            const std::vector<bool> inputs = make_inputs(bits, 3);
            const size_t ones = (inputs[0] ? 1 : 0) + (inputs[1] ? 1 : 0) + (inputs[2] ? 1 : 0);
            samples.push_back(sample{.inputs = inputs, .outputs = {ones >= 2}});
        }
        return samples;
    }

    // Two 2-bit numbers, a = x0 + 2 x1 and b = x2 + 2 x3, and their 3-bit sum, lowest bit first.
    static std::vector<sample> make_adder() {
        std::vector<sample> samples;
        for (size_t bits = 0; bits < 16; ++bits) {
            const size_t sum = (bits & 3) + ((bits >> 2) & 3);
            samples.push_back(sample{.inputs = make_inputs(bits, 4), .outputs = make_inputs(sum, 3)});
        }
        return samples;
    }

    static size_t count_output_lines(const std::string& printed) {
        std::istringstream lines(printed);
        std::string line;
        size_t output_lines = 0;
        while (std::getline(lines, line))
            output_lines += line.rfind("y", 0) == 0 ? 1 : 0;
        return output_lines;
    }

    void expect_solved(const std::vector<sample>& samples) {
        richter_annealing_runtime runtime(samples, seed);
        ASSERT_TRUE(runtime.start());
        EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
        const size_t start_size = runtime.size();
        runtime.search(iterations);
        EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
        EXPECT_LE(runtime.best_size(), start_size);
        EXPECT_GE(runtime.best_size(), 1u);
        EXPECT_EQ(count_output_lines(runtime.print()), samples[0].outputs.size());
    }
};

}

TEST_F(RichterAnnealingRuntimeIntegrationTest, SolvesTwoInputXor) {
    expect_solved(make_xor());
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, SolvesThreeInputMajority) {
    expect_solved(make_majority());
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, SolvesATwoBitAdderWithThreeOutputBits) {
    expect_solved(make_adder());
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, PrintsOneOutputLinePerOutputBit) {
    richter_annealing_runtime runtime(make_adder(), seed);
    ASSERT_TRUE(runtime.start());
    EXPECT_EQ(count_output_lines(runtime.print()), 3u);
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, TheBestPrintedModelHasOneOutputLinePerOutputBit) {
    richter_annealing_runtime runtime(make_adder(), seed);
    ASSERT_TRUE(runtime.start());
    runtime.search(iterations);
    EXPECT_EQ(count_output_lines(runtime.best_printed()), 3u);
    EXPECT_LE(runtime.best_iteration(), iterations);
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, SearchingInSeveralCallsKeepsTheModelFittingAndCountsEveryIteration) {
    const std::vector<sample> samples = make_majority();
    richter_annealing_runtime runtime(samples, seed);
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    runtime.search(iterations / 2);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
    runtime.search(iterations - iterations / 2);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
    EXPECT_LE(runtime.best_size(), start_size);
    EXPECT_LE(runtime.best_iteration(), iterations);
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, MeasuresAccuracyOnAHeldOutSample) {
    std::vector<sample> seen = make_majority();
    const sample held_out = seen.back();
    seen.pop_back();
    richter_annealing_runtime runtime(seen, seed);
    ASSERT_TRUE(runtime.start());
    runtime.search(iterations);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(seen).bits, 1.0);
    const double held_out_accuracy = runtime.measure_accuracy({held_out}).bits;
    EXPECT_TRUE(held_out_accuracy == 0.0 || held_out_accuracy == 1.0);
    std::vector<sample> all = seen;
    all.push_back(held_out);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(all).bits, (7.0 + held_out_accuracy) / 8.0);
}

TEST_F(RichterAnnealingRuntimeIntegrationTest, MeasuresTheShareOfOutputBitsGivenRight) {
    const std::vector<sample> samples = make_xor();
    richter_annealing_runtime runtime(samples, seed);
    ASSERT_TRUE(runtime.start());
    std::vector<sample> flipped = samples;
    flipped[0].outputs[0] = !flipped[0].outputs[0];
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(flipped).bits, 0.75);
    const double rows = static_cast<double>(flipped.size());
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(flipped).rows, (rows - 1.0) / rows);
}
