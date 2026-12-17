#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <random>
#include <string>
#include <vector>
#include <sys/resource.h>
#include <gtest/gtest.h>
#include "runtime/richter_dag_runtime.hpp"
#include "runtime/richter_runtime.hpp"
#include "value_objects/richter_dag_settings.hpp"
#include "value_objects/richter_settings.hpp"
#include "value_objects/sample.hpp"

namespace {

double read_setting(const char* name, double fallback) {
    const char* const value = std::getenv(name);
    return value == nullptr ? fallback : std::atof(value);
}

// The sum of two `width`-bit numbers, as `width + 1` bits, least significant first.
sample make_sum(uint64_t number, size_t width) {
    std::vector<bool> inputs;
    for (size_t index = 0; index < 2 * width; ++index)
        inputs.push_back(((number >> index) & 1) == 1);
    const uint64_t mask = (uint64_t{1} << width) - 1;
    const uint64_t sum = (number & mask) + ((number >> width) & mask);
    std::vector<bool> outputs;
    for (size_t index = 0; index <= width; ++index)
        outputs.push_back(((sum >> index) & 1) == 1);
    return sample{.inputs = std::move(inputs), .outputs = std::move(outputs)};
}

struct RichterDagComparison : public ::testing::Test {};

// One search of the adder, by the solver MANR_SOLVER names ("tree" or "dag"): MANR_ROWS training rows and 2,000
// held-out rows drawn apart from them by MANR_SEED, searched for MANR_SECONDS. Prints one line: the solver, rows, seed,
// iterations, seconds, peak memory in KiB, start and best size, held-out bit and row accuracy, and a string with one
// character per held-out row, 1 where the whole row is right, for a paired test between solvers.
template<typename IRuntime>
void run(IRuntime& runtime, const std::vector<sample>& held, const char* solver, size_t rows, size_t seed,
         double seconds) {
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    size_t iterations = 0;
    const auto began = std::chrono::steady_clock::now();
    const auto until = began + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
        runtime.search(1);
        ++iterations;
    }
    const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    const accuracy reached = runtime.measure_accuracy(held);
    std::string per_row;
    for (const sample& row : held)
        per_row += runtime.measure_accuracy(std::vector<sample>{row}).rows == 1.0 ? '1' : '0';
    rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    std::printf("RESULT %s %zu %zu %zu %.3f %ld %zu %zu %.5f %.5f %s\n", solver, rows, seed, iterations, spent,
                usage.ru_maxrss, start_size, runtime.size(), reached.bits, reached.rows, per_row.c_str());
    std::fflush(stdout);
}

}

TEST_F(RichterDagComparison, SearchesTheAdderOnce) {
    const char* const solver_name = std::getenv("MANR_SOLVER");
    if (solver_name == nullptr) GTEST_SKIP() << "MANR_SOLVER unset";
    const std::string solver = solver_name;
    const size_t width = static_cast<size_t>(read_setting("MANR_WIDTH", 8));
    const size_t rows = static_cast<size_t>(read_setting("MANR_ROWS", 3000));
    const size_t seed = static_cast<size_t>(read_setting("MANR_SEED", 1));
    const double seconds = read_setting("MANR_SECONDS", 60);
    const size_t held_count = 2000;
    std::vector<uint64_t> numbers;
    for (uint64_t number = 0; number < (uint64_t{1} << (2 * width)); ++number) numbers.push_back(number);
    std::mt19937_64 shuffle(seed);
    std::shuffle(numbers.begin(), numbers.end(), shuffle);
    ASSERT_GE(numbers.size(), rows + held_count);
    std::vector<sample> held;
    for (size_t index = 0; index < held_count; ++index) held.push_back(make_sum(numbers[index], width));
    std::vector<sample> shown;
    for (size_t index = held_count; index < held_count + rows; ++index)
        shown.push_back(make_sum(numbers[index], width));
    const richter_settings settings{.seed = seed,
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
                                    .cut_max_depth = 6};
    if (solver == "tree") {
        richter_runtime runtime(shown, settings);
        run(runtime, held, "tree", rows, seed, seconds);
        return;
    }
    richter_settings dag_richter = settings;
    dag_richter.temperature = read_setting("MANR_DAG_TEMPERATURE", settings.temperature);
    const richter_dag_settings dag_settings{.richter = dag_richter,
                                            .all_usages_permille =
                                                static_cast<size_t>(read_setting("MANR_ALL_USAGES_PERMILLE", 500)),
                                            .merge_permille = static_cast<size_t>(
                                                read_setting("MANR_MERGE_PERMILLE", k_core_default_merge_permille))};
    richter_dag_runtime runtime(shown, dag_settings);
    run(runtime, held, "dag", rows, seed, seconds);
}
