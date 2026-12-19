#include <cstddef>
#include <cstdint>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_dag_runtime.hpp"
#include "runtime/richter_gutenberg_runtime.hpp"
#include "synthesizers/boolean_helper_synthesizer.hpp"

namespace {

// Truth tables over a few input bits: the runtime whose cuts may be rewired fits them before and after searching and
// never grows its best; with only the keeping proposer it searches exactly as the runtime on shared syntax does, move
// for move, since keeping a cut's own wires draws nothing.
struct RichterGutenbergRuntimeIntegrationTest : public ::testing::Test {
    const richter_dag_settings dag_settings{.richter = {.seed = 7,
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
                                            .merge_permille = 50};
    const richter_gutenberg_settings settings{.dag = dag_settings,
                                          .wire_temperature = 2.0,
                                          .max_drawn_wires = k_core_default_max_drawn_wires,
                                          .added_wires = k_core_default_added_wires};
    const richter_gutenberg_settings keeping_settings{.dag = dag_settings,
                                                  .wire_temperature = 2.0,
                                                  .max_drawn_wires = 0,
                                                  .added_wires = 0};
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
};

}

TEST_F(RichterGutenbergRuntimeIntegrationTest, FitsAThreeBitAdderWhileItShrinksAndRewiresSomeCuts) {
    const std::vector<sample> samples = make_adder(3);
    richter_gutenberg_runtime runtime(samples, settings);
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    for (size_t chunk = 0; chunk < 10; ++chunk) {
        runtime.search(iterations / 10);
        ASSERT_DOUBLE_EQ(runtime.measure_accuracy(samples).bits, 1.0) << "after chunk " << chunk;
    }
    EXPECT_LT(runtime.best_size(), start_size);
    EXPECT_GT(runtime.rewired(), 0u);
    EXPECT_LE(runtime.rewired_written(), runtime.rewired());
}

TEST_F(RichterGutenbergRuntimeIntegrationTest, WithOnlyTheKeepingProposerSearchesAsTheRuntimeOnSharedSyntaxDoes) {
    const std::vector<sample> samples = make_adder(3);
    richter_gutenberg_runtime wired(samples, keeping_settings);
    richter_dag_runtime plain(samples, dag_settings);
    ASSERT_TRUE(wired.start());
    ASSERT_TRUE(plain.start());
    for (size_t chunk = 0; chunk < 10; ++chunk) {
        wired.search(iterations / 10);
        plain.search(iterations / 10);
        ASSERT_EQ(wired.size(), plain.size()) << "after chunk " << chunk;
        ASSERT_EQ(wired.print(), plain.print()) << "after chunk " << chunk;
    }
    EXPECT_EQ(wired.best_size(), plain.best_size());
    EXPECT_EQ(wired.best_iteration(), plain.best_iteration());
    EXPECT_EQ(wired.rewired(), 0u);
}

TEST_F(RichterGutenbergRuntimeIntegrationTest, DoesNotStartWhenTheStartModelSpendsMoreStepsThanTheBudget) {
    richter_gutenberg_settings tight = settings;
    tight.dag.richter.budget = 1;
    richter_gutenberg_runtime runtime(make_adder(2), tight);
    EXPECT_FALSE(runtime.start());
}
