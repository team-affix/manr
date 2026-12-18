#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_runtime.hpp"
#include "runtime/richter_tabled_runtime.hpp"

namespace {

// Truth tables over a few input bits, and a check that a runtime with tabled helper reuse fits them before and after
// searching, and moves exactly as the plain runtime does: the same seed gives the same models, move for move.
struct RichterTabledRuntimeIntegrationTest : public ::testing::Test {
    static constexpr uint64_t seed_value = 7;
    const richter_settings seed{.seed = seed_value,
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
                                .budget = k_core_default_budget};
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
        richter_tabled_runtime runtime(samples, seed);
        ASSERT_TRUE(runtime.start());
        EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
        const size_t start_size = runtime.size();
        runtime.search(iterations);
        EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
        EXPECT_LE(runtime.best_size(), start_size);
        EXPECT_GE(runtime.best_size(), 1u);
        EXPECT_EQ(count_output_lines(runtime.print()), samples[0].outputs.size());
    }

    // Two `width`-bit numbers from a fixed generator, and their sum or product, lowest bit first.
    static std::vector<sample> make_arithmetic(size_t width, size_t count, bool multiplying, uint64_t generator_seed) {
        std::vector<sample> samples;
        uint64_t state = generator_seed;
        for (size_t row = 0; row < count; ++row) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            const uint64_t left = (state >> 20) & ((uint64_t{1} << width) - 1);
            const uint64_t right = (state >> 40) & ((uint64_t{1} << width) - 1);
            const uint64_t result = multiplying ? left * right : left + right;
            std::vector<bool> inputs = make_inputs(left, width);
            const std::vector<bool> high = make_inputs(right, width);
            inputs.insert(inputs.end(), high.begin(), high.end());
            samples.push_back(sample{.inputs = inputs, .outputs = make_inputs(result, multiplying ? 2 * width
                                                                                                  : width + 1)});
        }
        return samples;
    }

    // Runs the plain and the tabled runtime side by side on the same samples and settings, and expects the same
    // model, the same best and the same size after every chunk of moves. Returns after how many chunks the model had
    // a helper, so a test can show the helper synthesizers had something to propose.
    static size_t expect_same_moves(const std::vector<sample>& samples, const richter_settings& settings, size_t chunks,
                                    size_t chunk) {
        richter_runtime plain(samples, settings);
        richter_tabled_runtime tabled(samples, settings);
        size_t helpful_chunks = 0;
        EXPECT_EQ(plain.start(), tabled.start());
        EXPECT_EQ(plain.print(), tabled.print());
        for (size_t done = 0; done < chunks; ++done) {
            plain.search(chunk);
            tabled.search(chunk);
            EXPECT_EQ(plain.size(), tabled.size()) << "after " << (done + 1) * chunk << " moves";
            EXPECT_EQ(plain.print(), tabled.print()) << "after " << (done + 1) * chunk << " moves";
            EXPECT_EQ(plain.best_size(), tabled.best_size());
            EXPECT_EQ(plain.best_iteration(), tabled.best_iteration());
            EXPECT_EQ(plain.best_printed(), tabled.best_printed());
            helpful_chunks += count_helper_lines(tabled.print()) > 0 ? 1 : 0;
        }
        EXPECT_EQ(plain.measure_accuracy(samples), tabled.measure_accuracy(samples));
        return helpful_chunks;
    }
    static size_t count_helper_lines(const std::string& printed) {
        std::istringstream lines(printed);
        std::string line;
        size_t helper_lines = 0;
        while (std::getline(lines, line))
            helper_lines += line.rfind("y", 0) != 0 && line.find(" = ") != std::string::npos ? 1 : 0;
        return helper_lines;
    }
};

}

TEST_F(RichterTabledRuntimeIntegrationTest, SolvesTwoInputXor) {
    expect_solved(make_xor());
}

TEST_F(RichterTabledRuntimeIntegrationTest, SolvesThreeInputMajority) {
    expect_solved(make_majority());
}

TEST_F(RichterTabledRuntimeIntegrationTest, SolvesATwoBitAdderWithThreeOutputBits) {
    expect_solved(make_adder());
}

TEST_F(RichterTabledRuntimeIntegrationTest, PrintsOneOutputLinePerOutputBit) {
    richter_tabled_runtime runtime(make_adder(), seed);
    ASSERT_TRUE(runtime.start());
    EXPECT_EQ(count_output_lines(runtime.print()), 3u);
}

TEST_F(RichterTabledRuntimeIntegrationTest, TheBestPrintedModelHasOneOutputLinePerOutputBit) {
    richter_tabled_runtime runtime(make_adder(), seed);
    ASSERT_TRUE(runtime.start());
    runtime.search(iterations);
    EXPECT_EQ(count_output_lines(runtime.best_printed()), 3u);
    EXPECT_LE(runtime.best_iteration(), iterations);
}

TEST_F(RichterTabledRuntimeIntegrationTest, MeasuresAccuracyOnAHeldOutSample) {
    std::vector<sample> seen = make_majority();
    const sample held_out = seen.back();
    seen.pop_back();
    richter_tabled_runtime runtime(seen, seed);
    ASSERT_TRUE(runtime.start());
    runtime.search(iterations);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(seen).bits, 1.0);
    const double held_out_accuracy = runtime.measure_accuracy({held_out}).bits;
    EXPECT_TRUE(held_out_accuracy == 0.0 || held_out_accuracy == 1.0);
    std::vector<sample> all = seen;
    all.push_back(held_out);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(all).bits, (7.0 + held_out_accuracy) / 8.0);
}

TEST_F(RichterTabledRuntimeIntegrationTest, MeasuresTheShareOfOutputBitsGivenRight) {
    const std::vector<sample> samples = make_xor();
    richter_tabled_runtime runtime(samples, seed);
    ASSERT_TRUE(runtime.start());
    std::vector<sample> flipped = samples;
    flipped[0].outputs[0] = !flipped[0].outputs[0];
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(flipped).bits, 0.75);
    const double rows = static_cast<double>(flipped.size());
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(flipped).rows, (rows - 1.0) / rows);
}

TEST_F(RichterTabledRuntimeIntegrationTest, MovesAsThePlainRuntimeDoesOnTheTwoBitAdder) {
    expect_same_moves(make_adder(), seed, 10, 50);
}

TEST_F(RichterTabledRuntimeIntegrationTest, MovesAsThePlainRuntimeDoesWhenHelperMovesAreFrequent) {
    richter_settings helpful = seed;
    helpful.helper_permille = 400;
    expect_same_moves(make_adder(), helpful, 10, 50);
}

TEST_F(RichterTabledRuntimeIntegrationTest, MovesAsThePlainRuntimeDoesOnASampledFourBitAdderUnderManySeeds) {
    const std::vector<sample> samples = make_arithmetic(4, 20, false, 3);
    for (uint64_t seed_number = 1; seed_number <= 2; ++seed_number) {
        richter_settings seeded = seed;
        seeded.seed = seed_number;
        seeded.helper_permille = 300;
        expect_same_moves(samples, seeded, 3, 50);
    }
}

TEST_F(RichterTabledRuntimeIntegrationTest, MovesAsThePlainRuntimeDoesOnASampledThreeBitMultiplier) {
    richter_settings helpful = seed;
    helpful.helper_permille = 300;
    expect_same_moves(make_arithmetic(3, 20, true, 5), helpful, 3, 50);
}

TEST_F(RichterTabledRuntimeIntegrationTest, MovesAsThePlainRuntimeDoesWhenFewWiringsMayBeTried) {
    richter_settings capped = seed;
    capped.helper_permille = 300;
    capped.max_wirings = 7;
    expect_same_moves(make_arithmetic(4, 40, false, 9), capped, 6, 50);
}
