#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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

// The sum of two `width`-bit numbers, as `width + 1` bits, or with `multiplying` their product, as `2 * width` bits,
// least significant first.
sample make_row(uint64_t number, size_t width, bool multiplying) {
    std::vector<bool> inputs;
    for (size_t index = 0; index < 2 * width; ++index)
        inputs.push_back(((number >> index) & 1) == 1);
    const uint64_t mask = (uint64_t{1} << width) - 1;
    const uint64_t left = number & mask;
    const uint64_t right = (number >> width) & mask;
    const uint64_t result = multiplying ? left * right : left + right;
    const size_t output_count = multiplying ? 2 * width : width + 1;
    std::vector<bool> outputs;
    for (size_t index = 0; index < output_count; ++index)
        outputs.push_back(((result >> index) & 1) == 1);
    return sample{.inputs = std::move(inputs), .outputs = std::move(outputs)};
}

struct RichterDagComparison : public ::testing::Test {};

// The held-out rows by their number of wrong bits (0, 1, 2, ...), and one character per row, 1 where it is wholly
// right.
std::vector<size_t> count_rows_by_wrong_bits(const accuracy& measured, size_t output_count) {
    std::vector<size_t> counts(output_count + 1, 0);
    for (const size_t wrong : measured.wrong_bits_by_row) ++counts[wrong];
    return counts;
}

std::string mark_right_rows(const accuracy& measured) {
    std::string marks;
    for (const size_t wrong : measured.wrong_bits_by_row) marks += wrong == 0 ? '1' : '0';
    return marks;
}

std::string join(const std::vector<size_t>& counts) {
    std::string joined;
    for (const size_t count : counts) joined += (joined.empty() ? "" : ",") + std::to_string(count);
    return joined;
}

long peak_memory() {
    rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    return usage.ru_maxrss;
}

// Writes the current model, and the best so far, to MANR_OUT/<solver>-<seed>-<minute>.txt, when MANR_OUT is set.
template<typename IRuntime>
void save_models(IRuntime& runtime, const char* solver, size_t seed, size_t minute) {
    const char* const folder = std::getenv("MANR_OUT");
    if (folder == nullptr) return;
    const std::string path = std::string(folder) + "/" + solver + "-" + std::to_string(seed) + "-" +
                             std::to_string(minute) + ".txt";
    std::ofstream file(path);
    file << "current, " << runtime.size() << " nodes:\n" << runtime.print() << "\n\nbest, " << runtime.best_size()
         << " nodes at iteration " << runtime.best_iteration() << ":\n" << runtime.best_printed() << "\n";
}

// One line per snapshot: minute, search seconds, iterations, current and best size, the best's iteration, peak memory
// in KiB; bit and row accuracy on the held-out rows, the held-out rows by their number of wrong bits (0, 1, 2, ...),
// and the wrong held-out rows at each output bit, least significant first. Training rows are never measured: every
// model fits them.
template<typename IRuntime>
void print_snapshot(IRuntime& runtime, const std::vector<sample>& held, const char* solver, size_t seed,
                    size_t minute, double searched, size_t iterations) {
    const accuracy unseen = runtime.measure_accuracy(held);
    const size_t output_count = held.front().outputs.size();
    std::printf("SNAPSHOT %s %zu minute=%zu seconds=%.1f iterations=%zu size=%zu best=%zu best_iteration=%zu "
                "memory=%ld held_bits=%.5f held_rows=%.5f held_wrong_bits=%s held_wrong_at=%s\n",
                solver, seed, minute, searched, iterations, runtime.size(), runtime.best_size(),
                runtime.best_iteration(), peak_memory(), unseen.bits, unseen.rows,
                join(count_rows_by_wrong_bits(unseen, output_count)).c_str(),
                join(unseen.wrong_rows_by_bit).c_str());
    std::fflush(stdout);
    save_models(runtime, solver, seed, minute);
}

// One search of the adder, or the multiplier when MANR_PROBLEM is "mul", by the solver MANR_SOLVER names ("tree" or
// "dag"): MANR_ROWS training rows and 2,000 held-out rows drawn apart from them by MANR_SEED, searched for
// MANR_SECONDS of search time. A snapshot is printed (and the models saved) at the start and after every minute of
// search, the time it takes left out. Last comes one line: the solver, rows, seed, iterations, seconds, peak memory
// in KiB, start and final size, held-out bit and row accuracy, and a string with one character per held-out row, 1
// where the whole row is right, for a paired test.
template<typename IRuntime>
void run(IRuntime& runtime, const std::vector<sample>& held, const char* solver,
         size_t rows, size_t seed, double seconds) {
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    size_t iterations = 0;
    double searched = 0;
    size_t minute = 0;
    print_snapshot(runtime, held, solver, seed, minute, searched, iterations);
    while (searched < seconds) {
        const double until = std::min(seconds, 60.0 * static_cast<double>(minute + 1));
        const auto began = std::chrono::steady_clock::now();
        while (searched + std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() < until) {
            runtime.search(1);
            ++iterations;
        }
        searched += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        ++minute;
        print_snapshot(runtime, held, solver, seed, minute, searched, iterations);
    }
    const accuracy unseen = runtime.measure_accuracy(held);
    std::printf("RESULT %s %zu %zu %zu %.3f %ld %zu %zu %.5f %.5f %s\n", solver, rows, seed, iterations, searched,
                peak_memory(), start_size, runtime.size(), unseen.bits, unseen.rows, mark_right_rows(unseen).c_str());
    std::fflush(stdout);
}

}

TEST_F(RichterDagComparison, SearchesTheAdderOnce) {
    const char* const solver_name = std::getenv("MANR_SOLVER");
    if (solver_name == nullptr) GTEST_SKIP() << "MANR_SOLVER unset";
    const std::string solver = solver_name;
    const size_t width = static_cast<size_t>(read_setting("MANR_WIDTH", 8));
    const char* const problem = std::getenv("MANR_PROBLEM");
    const bool multiplying = problem != nullptr && std::string(problem) == "mul";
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
    for (size_t index = 0; index < held_count; ++index) held.push_back(make_row(numbers[index], width, multiplying));
    std::vector<sample> shown;
    for (size_t index = held_count; index < held_count + rows; ++index)
        shown.push_back(make_row(numbers[index], width, multiplying));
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
                                            .merge_permille = static_cast<size_t>(
                                                read_setting("MANR_MERGE_PERMILLE", k_core_default_merge_permille))};
    richter_dag_runtime runtime(shown, dag_settings);
    run(runtime, held, "dag", rows, seed, seconds);
}
