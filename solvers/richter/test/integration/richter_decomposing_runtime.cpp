#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_decomposing_runtime.hpp"
#include "synthesizers/boolean_helper_synthesizer.hpp"

namespace {

// Truth tables over a few input bits, and checks that the runtime on shared syntax that also decomposes fits them before and after
// searching, never grows its best, and prints every model in text that grows with its nodes.
struct RichterDecomposingRuntimeIntegrationTest : public ::testing::Test {
    const richter_decomposing_settings settings{.dag = {.richter = {.seed = 7,
                                                    .law_permille = 100,
                                                    .growing_law_permille = 200,
                                                    .helper_permille = 50,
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
                                        .merge_permille = 50},
                                                .max_splits = k_boolean_default_max_splits,
                                                .max_decompositions = k_boolean_default_max_decompositions};
    static constexpr size_t iterations = 300;

    static std::vector<bool> make_inputs(size_t bits, size_t input_count) {
        std::vector<bool> inputs;
        for (size_t index = 0; index < input_count; ++index)
            inputs.push_back(((bits >> index) & 1) != 0);
        return inputs;
    }

    // Two `width`-bit numbers, every pair, and their sum, lowest bit first.
    static std::vector<sample> make_adder(size_t width) {
        std::vector<sample> samples;
        for (size_t bits = 0; bits < (size_t{1} << (2 * width)); ++bits) {
            const size_t mask = (size_t{1} << width) - 1;
            const size_t sum = (bits & mask) + ((bits >> width) & mask);
            samples.push_back(sample{.inputs = make_inputs(bits, 2 * width), .outputs = make_inputs(sum, width + 1)});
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
};

}

TEST_F(RichterDecomposingRuntimeIntegrationTest, FitsATwoBitAdderBeforeAndAfterSearching) {
    const std::vector<sample> samples = make_adder(2);
    richter_decomposing_runtime runtime(samples, settings);
    ASSERT_TRUE(runtime.start());
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
    const size_t start_size = runtime.size();
    runtime.search(iterations);
    EXPECT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0);
    EXPECT_LE(runtime.best_size(), start_size);
    EXPECT_EQ(count_output_lines(runtime.print()), 3u);
    EXPECT_EQ(count_output_lines(runtime.best_printed()), 3u);
}

TEST_F(RichterDecomposingRuntimeIntegrationTest, FitsAThreeBitAdderWhileItShrinks) {
    const std::vector<sample> samples = make_adder(3);
    richter_decomposing_runtime runtime(samples, settings);
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    for (size_t chunk = 0; chunk < 10; ++chunk) {
        runtime.search(iterations / 10);
        ASSERT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0) << "after chunk " << chunk;
    }
    EXPECT_LT(runtime.best_size(), start_size);
}

TEST_F(RichterDecomposingRuntimeIntegrationTest, DoesNotStartWhenTheStartModelSpendsMoreStepsThanTheBudget) {
    const std::vector<sample> samples = make_adder(2);
    richter_decomposing_settings tight = settings;
    tight.dag.richter.budget = 1;
    richter_decomposing_runtime runtime(samples, tight);
    EXPECT_FALSE(runtime.start());
}

TEST_F(RichterDecomposingRuntimeIntegrationTest, FitsAFiveBitParityWhileItShrinks) {
    std::vector<sample> samples;
    for (size_t bits = 0; bits < 32; ++bits)
        samples.push_back(sample{.inputs = make_inputs(bits, 5), .outputs = {__builtin_popcountll(bits) % 2 == 1}});
    richter_decomposing_runtime runtime(samples, settings);
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    for (size_t chunk = 0; chunk < 10; ++chunk) {
        runtime.search(iterations / 10);
        ASSERT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0) << "after chunk " << chunk;
    }
    EXPECT_LE(runtime.best_size(), start_size);
}
