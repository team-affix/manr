#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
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

// How the current model does on some rows: bit and row accuracy, how many rows have each number of wrong bits, and
// how many rows are wrong at each output bit. A row's wrong bits come from its own bit accuracy. The wrong rows at a
// bit come from flipping that bit of every expected output at once: each wrong row then counts right and each right
// row wrong, so the change in bit accuracy gives the count.
struct row_errors {
    accuracy overall;
    std::vector<size_t> rows_by_wrong_bits;
    std::vector<size_t> wrong_rows_by_bit;
    std::string per_row;
};

template<typename IRuntime>
row_errors measure_errors(const IRuntime& runtime, const std::vector<sample>& rows) {
    const size_t output_count = rows.front().outputs.size();
    const double row_count = static_cast<double>(rows.size());
    row_errors measured{.overall = runtime.measure_accuracy(rows),
                        .rows_by_wrong_bits = std::vector<size_t>(output_count + 1, 0),
                        .wrong_rows_by_bit = std::vector<size_t>(output_count, 0),
                        .per_row = {}};
    for (const sample& row : rows) {
        const double right = runtime.measure_accuracy(std::vector<sample>{row}).bits;
        const size_t wrong = static_cast<size_t>(std::lround((1.0 - right) * static_cast<double>(output_count)));
        ++measured.rows_by_wrong_bits[wrong];
        measured.per_row += wrong == 0 ? '1' : '0';
    }
    for (size_t bit = 0; bit < output_count; ++bit) {
        std::vector<sample> flipped = rows;
        for (sample& row : flipped) row.outputs[bit] = !row.outputs[bit];
        const double change = (runtime.measure_accuracy(flipped).bits - measured.overall.bits) *
                              static_cast<double>(output_count) * row_count;
        measured.wrong_rows_by_bit[bit] = static_cast<size_t>(std::lround((row_count + change) / 2.0));
    }
    return measured;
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
// in KiB; bit and row accuracy on the training and held-out rows; then for each, the rows by their number of wrong
// bits (0, 1, 2, ...) and the wrong rows at each output bit, least significant first.
template<typename IRuntime>
void print_snapshot(IRuntime& runtime, const std::vector<sample>& shown, const std::vector<sample>& held,
                    const char* solver, size_t seed, size_t minute, double searched, size_t iterations) {
    const row_errors trained = measure_errors(runtime, shown);
    const row_errors unseen = measure_errors(runtime, held);
    std::printf("SNAPSHOT %s %zu minute=%zu seconds=%.1f iterations=%zu size=%zu best=%zu best_iteration=%zu "
                "memory=%ld train_bits=%.5f train_rows=%.5f held_bits=%.5f held_rows=%.5f "
                "train_wrong_bits=%s held_wrong_bits=%s train_wrong_at=%s held_wrong_at=%s\n",
                solver, seed, minute, searched, iterations, runtime.size(),
                runtime.best_size(), runtime.best_iteration(), peak_memory(), trained.overall.bits,
                trained.overall.rows, unseen.overall.bits, unseen.overall.rows,
                join(trained.rows_by_wrong_bits).c_str(), join(unseen.rows_by_wrong_bits).c_str(),
                join(trained.wrong_rows_by_bit).c_str(), join(unseen.wrong_rows_by_bit).c_str());
    std::fflush(stdout);
    save_models(runtime, solver, seed, minute);
}

// One search of the adder, or the multiplier when MANR_PROBLEM is "mul", by the solver MANR_SOLVER names ("tree" or
// "dag"): MANR_ROWS training rows and 2,000 held-out rows drawn apart from them by MANR_SEED, searched for
// MANR_SECONDS of search time. A snapshot is printed (and the models saved) at the start and after every minute of
// search, the time it takes left out. Last comes one line: the solver, rows, seed, iterations, seconds, peak memory in KiB, start and final size, held-out bit and row
// accuracy, and a string with one character per held-out row, 1 where the whole row is right, for a paired test.
template<typename IRuntime>
void run(IRuntime& runtime, const std::vector<sample>& shown, const std::vector<sample>& held, const char* solver,
         size_t rows, size_t seed, double seconds) {
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    size_t iterations = 0;
    double searched = 0;
    size_t minute = 0;
    print_snapshot(runtime, shown, held, solver, seed, minute, searched, iterations);
    while (searched < seconds) {
        const double until = std::min(seconds, 60.0 * static_cast<double>(minute + 1));
        const auto began = std::chrono::steady_clock::now();
        while (searched + std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() < until) {
            runtime.search(1);
            ++iterations;
        }
        searched += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        ++minute;
        print_snapshot(runtime, shown, held, solver, seed, minute, searched, iterations);
    }
    const row_errors unseen = measure_errors(runtime, held);
    std::printf("RESULT %s %zu %zu %zu %.3f %ld %zu %zu %.5f %.5f %s\n", solver, rows, seed, iterations, searched,
                peak_memory(), start_size, runtime.size(), unseen.overall.bits, unseen.overall.rows,
                unseen.per_row.c_str());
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
        run(runtime, shown, held, "tree", rows, seed, seconds);
        return;
    }
    richter_settings dag_richter = settings;
    dag_richter.temperature = read_setting("MANR_DAG_TEMPERATURE", settings.temperature);
    const richter_dag_settings dag_settings{.richter = dag_richter,
                                            .merge_permille = static_cast<size_t>(
                                                read_setting("MANR_MERGE_PERMILLE", k_core_default_merge_permille))};
    richter_dag_runtime runtime(shown, dag_settings);
    run(runtime, shown, held, "dag", rows, seed, seconds);
}
