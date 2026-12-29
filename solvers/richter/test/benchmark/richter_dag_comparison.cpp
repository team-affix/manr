#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <fstream>
#include <algorithm>
#include <array>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>
#include <sys/resource.h>
#include <gtest/gtest.h>
#include "runtime/richter_dag_runtime.hpp"
#include "runtime/richter_mercalli_runtime.hpp"
#include "runtime/richter_gutenberg_runtime.hpp"
#include "runtime/richter_kanamori_runtime.hpp"
#include "runtime/richter_lehmann_runtime.hpp"
#include "runtime/richter_mallet_runtime.hpp"
#include "runtime/richter_aki_runtime.hpp"
#include "runtime/richter_benioff_runtime.hpp"
#include "runtime/richter_oldham_runtime.hpp"
#include "runtime/richter_milne_runtime.hpp"
#include "runtime/richter_omori_runtime.hpp"
#include "runtime/richter_wiechert_runtime.hpp"
#include "runtime/richter_runtime.hpp"
#include "value_objects/richter_dag_settings.hpp"
#include "value_objects/richter_settings.hpp"
#include "value_objects/sample.hpp"

namespace {

double read_setting(const char* name, double fallback) {
    const char* const value = std::getenv(name);
    return value == nullptr ? fallback : std::atof(value);
}

// How many cities a shortest-paths problem has: "paths" four, "paths5" five, and so on; 0 for any other problem.
size_t count_cities(const std::string& problem) {
    if (problem.rfind("paths", 0) != 0) return 0;
    return problem == "paths" ? 4 : static_cast<size_t>(std::stoul(problem.substr(5)));
}

// The roads between `cities` cities in the order a row lists their lengths: (0,1), (0,2), ..., (1,2), ...
std::vector<std::array<size_t, 2>> list_roads(size_t cities) {
    std::vector<std::array<size_t, 2>> roads;
    for (size_t from = 0; from < cities; ++from)
        for (size_t to = from + 1; to < cities; ++to) roads.push_back({from, to});
    return roads;
}

// How many bits are drawn for a row of the problem: four numbers to sort, one length per road for a shortest-paths
// problem, else two numbers.
size_t count_drawn_bits(const std::string& problem, size_t width) {
    const size_t cities = count_cities(problem);
    if (cities != 0) return list_roads(cities).size() * width;
    return problem == "sort" ? 4 * width : 2 * width;
}

// The shortest distances between every pair of the `cities` cities of a shortest-paths row (Floyd-Warshall), in the
// order of `list_roads`: every road is there, so none is longer than its road.
std::vector<uint64_t> find_shortest_distances(uint64_t number, size_t width, size_t cities) {
    const uint64_t mask = (uint64_t{1} << width) - 1;
    const std::vector<std::array<size_t, 2>> roads = list_roads(cities);
    std::vector<std::vector<uint64_t>> distances(cities, std::vector<uint64_t>(cities, 0));
    for (size_t road = 0; road < roads.size(); ++road) {
        const uint64_t length = (number >> (road * width)) & mask;
        distances[roads[road][0]][roads[road][1]] = length;
        distances[roads[road][1]][roads[road][0]] = length;
    }
    for (size_t via = 0; via < cities; ++via)
        for (size_t from = 0; from < cities; ++from)
            for (size_t to = 0; to < cities; ++to)
                distances[from][to] = std::min(distances[from][to], distances[from][via] + distances[via][to]);
    std::vector<uint64_t> shortest;
    for (const std::array<size_t, 2>& road : roads) shortest.push_back(distances[road[0]][road[1]]);
    return shortest;
}

// How many input bits a row of the problem has: for "mulrel", two numbers and a third twice as wide, else the drawn
// bits.
size_t count_inputs(const std::string& problem, size_t width) {
    const bool relating = problem == "mulrel" || problem == "mulflip" || problem == "mulmany";
    return relating ? 4 * width : count_drawn_bits(problem, width);
}

// A fixed scramble of a number (splitmix64), so that what a "mulrel" row asks is set by the row's two numbers alone.
uint64_t scramble(uint64_t number) {
    uint64_t mixed = number + 0x9e3779b97f4a7c15ULL;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}

// The three numbers of a "mulrel" row drawn as `left` and `right`, started from the two and their product: on a
// quarter of the rows, kept as they are; on three eighths, one of the three, each as likely, replaced by any other
// number as wide (`width` bits for the first two, `2 * width` for the product); on the last three eighths, one bit of
// the `4 * width` bits of all three flipped, each bit as likely. Which, and the other number or the bit, follow from
// the scramble of the two drawn numbers.
std::array<uint64_t, 3> make_triple(uint64_t left, uint64_t right, size_t width) {
    std::array<uint64_t, 3> numbers{left, right, left * right};
    const uint64_t scrambled = scramble(left | (right << width));
    const bool holding = (scrambled & 3) == 0;
    if (holding) return numbers;
    const bool flipping = ((scrambled >> 2) & 1) == 1;
    if (flipping) {
        const size_t bit = static_cast<size_t>((scrambled >> 8) % (4 * width));
        const size_t place = bit < width ? 0 : bit < 2 * width ? 1 : 2;
        const size_t offset = place == 0 ? 0 : place == 1 ? width : 2 * width;
        numbers[place] ^= uint64_t{1} << (bit - offset);
        return numbers;
    }
    const size_t replaced = static_cast<size_t>((scrambled >> 3) % 3);
    const size_t replaced_width = replaced == 2 ? 2 * width : width;
    const uint64_t other = (scrambled >> 16) & ((uint64_t{1} << replaced_width) - 1);
    numbers[replaced] = other == numbers[replaced] ? other ^ 1 : other;
    return numbers;
}

// The three numbers of a "mulflip" row drawn as `left` and `right`, started from the two and their product: on half
// the rows, kept as they are; on the other half, one bit of the `4 * width` bits of all three flipped, each bit as
// likely. Which follow from the scramble of the two drawn numbers.
std::array<uint64_t, 3> make_flipped_triple(uint64_t left, uint64_t right, size_t width) {
    std::array<uint64_t, 3> numbers{left, right, left * right};
    const uint64_t scrambled = scramble(left | (right << width));
    const bool holding = (scrambled & 1) == 0;
    if (holding) return numbers;
    const size_t bit = static_cast<size_t>((scrambled >> 8) % (4 * width));
    const size_t place = bit < width ? 0 : bit < 2 * width ? 1 : 2;
    const size_t offset = place == 0 ? 0 : place == 1 ? width : 2 * width;
    numbers[place] ^= uint64_t{1} << (bit - offset);
    return numbers;
}

// The most bits a "mulmany" row flips.
constexpr size_t k_most_flipped_bits = 12;

// The three numbers of a "mulmany" row drawn as `left` and `right`, started from the two and their product: on half
// the rows, kept as they are; on the other half, between 1 and `k_most_flipped_bits` distinct bits of the `4 * width`
// bits of all three flipped, each count as likely and each bit as likely. A flip that leaves the first two still
// multiplying to the third is drawn again, so such a row never holds. All of it follows from the scramble of the two
// drawn numbers.
std::array<uint64_t, 3> make_perturbed_triple(uint64_t left, uint64_t right, size_t width) {
    const std::array<uint64_t, 3> kept{left, right, left * right};
    uint64_t scrambled = scramble(left | (right << width));
    const bool holding = (scrambled & 1) == 0;
    if (holding) return kept;
    const size_t bit_count = 4 * width;
    const size_t drawn_count = 1 + static_cast<size_t>((scrambled >> 1) % k_most_flipped_bits);
    const size_t flip_count = std::min(drawn_count, bit_count);
    while (true) {
        std::array<uint64_t, 3> numbers = kept;
        std::vector<bool> flipped(bit_count, false);
        for (size_t done = 0; done < flip_count;) {
            scrambled = scramble(scrambled);
            const size_t bit = static_cast<size_t>(scrambled % bit_count);
            if (flipped[bit]) continue;
            flipped[bit] = true;
            ++done;
            const size_t place = bit < width ? 0 : bit < 2 * width ? 1 : 2;
            const size_t offset = place == 0 ? 0 : place == 1 ? width : 2 * width;
            numbers[place] ^= uint64_t{1} << (bit - offset);
        }
        if (numbers[0] * numbers[1] != numbers[2]) return numbers;
    }
}

// One row of the problem, least significant bit first. "add": the sum of two `width`-bit numbers, as `width + 1`
// bits; "mul": their product, as `2 * width` bits; "absdiff": their distance |left - right|, as `width` bits;
// "paths" (four cities), "paths5" (five), ...: one `width`-bit length per road between every two cities
// (`list_roads`), and every shortest distance (`find_shortest_distances`), `width` bits each; "sort": four `width`-bit numbers, the first in the lowest bits, and
// the same four sorted, smallest first, as `4 * width` bits; "mulrel": two `width`-bit numbers and a third of `2 *
// width` bits (`make_triple`), and one bit, whether the first two multiply to the third; "mulflip": the same, with
// the three numbers from `make_flipped_triple`; "mulmany": the same, from `make_perturbed_triple`.
sample make_row(uint64_t number, size_t width, const std::string& problem) {
    const uint64_t mask = (uint64_t{1} << width) - 1;
    if (problem == "mulrel" || problem == "mulflip" || problem == "mulmany") {
        const uint64_t left = number & mask;
        const uint64_t right = (number >> width) & mask;
        const std::array<uint64_t, 3> numbers = problem == "mulrel"    ? make_triple(left, right, width)
                                                : problem == "mulflip" ? make_flipped_triple(left, right, width)
                                                                       : make_perturbed_triple(left, right, width);
        std::vector<bool> inputs;
        for (size_t index = 0; index < width; ++index)
            inputs.push_back(((numbers[0] >> index) & 1) == 1);
        for (size_t index = 0; index < width; ++index)
            inputs.push_back(((numbers[1] >> index) & 1) == 1);
        for (size_t index = 0; index < 2 * width; ++index)
            inputs.push_back(((numbers[2] >> index) & 1) == 1);
        return sample{.inputs = std::move(inputs), .outputs = {numbers[0] * numbers[1] == numbers[2]}};
    }
    std::vector<bool> inputs;
    for (size_t index = 0; index < count_inputs(problem, width); ++index)
        inputs.push_back(((number >> index) & 1) == 1);
    std::vector<uint64_t> results;
    size_t result_width = width;
    const size_t cities = count_cities(problem);
    if (cities != 0) results = find_shortest_distances(number, width, cities);
    if (problem == "sort") {
        for (size_t place = 0; place < 4; ++place) results.push_back((number >> (place * width)) & mask);
        std::sort(results.begin(), results.end());
    }
    if (problem != "sort" && cities == 0) {
        const uint64_t left = number & mask;
        const uint64_t right = (number >> width) & mask;
        const bool multiplying = problem == "mul";
        const bool differencing = problem == "absdiff";
        const uint64_t difference = left >= right ? left - right : right - left;
        results.push_back(differencing ? difference : multiplying ? left * right : left + right);
        result_width = differencing ? width : multiplying ? 2 * width : width + 1;
    }
    std::vector<bool> outputs;
    for (const uint64_t result : results)
        for (size_t index = 0; index < result_width; ++index)
            outputs.push_back(((result >> index) & 1) == 1);
    return sample{.inputs = std::move(inputs), .outputs = std::move(outputs)};
}

// The settings both searches run with. A cut's root is drawn as likely as the nodes below it, up to
// MANR_CUT_MAX_ROOT_WEIGHT (16 unless set); moves are weighed at MANR_TEMPERATURE (2 unless set) and laws grow the
// model with odds MANR_GROWING_PERMILLE in a thousand (200 unless set).
richter_settings make_settings(size_t seed) {
    return richter_settings{.seed = seed,
                            .law_permille = k_core_default_law_permille,
                            .growing_law_permille = static_cast<size_t>(read_setting("MANR_GROWING_PERMILLE", 200)),
                            .helper_permille = k_core_default_helper_permille,
                            .temperature = read_setting("MANR_TEMPERATURE", 2.0),
                            .max_enumerated = k_boolean_default_max_candidates,
                            .max_enumerated_size = k_boolean_default_max_size,
                            .max_fits = k_boolean_default_max_fits,
                            .max_wirings = k_boolean_default_max_wirings,
                            .random_terms = k_boolean_default_random_terms,
                            .random_term_children_permille = 500,
                            .cut_max_root_weight = static_cast<size_t>(read_setting("MANR_CUT_MAX_ROOT_WEIGHT", 16)),
                            .cut_whole_subtree_permille = 50,
                            .cut_stop_permille = 500,
                            .cut_child_mean_permille = 1500,
                            .cut_max_depth = 6,
                            .budget = static_cast<size_t>(
                                read_setting("MANR_BUDGET", static_cast<double>(k_core_default_budget)))};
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
// in KiB, the seconds the snapshot took (measuring and saving); bit and row accuracy on the held-out rows, the held-out
// rows by their number of wrong bits (0, 1, 2, ...), and the wrong held-out rows at each output bit, least significant
// first. Training rows are never measured: every model fits them.
template<typename IRuntime>
void print_snapshot(IRuntime& runtime, const std::vector<sample>& held, const char* solver, size_t seed,
                    size_t minute, double searched, size_t iterations) {
    const auto began = std::chrono::steady_clock::now();
    const accuracy unseen = runtime.measure_accuracy(held);
    save_models(runtime, solver, seed, minute);
    const double taken = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    const size_t output_count = held.front().outputs.size();
    std::printf("SNAPSHOT %s %zu minute=%zu seconds=%.1f iterations=%zu size=%zu best=%zu best_iteration=%zu "
                "memory=%ld snapshot_seconds=%.3f held_bits=%.5f held_rows=%.5f held_wrong_bits=%s "
                "held_wrong_at=%s\n",
                solver, seed, minute, searched, iterations, runtime.size(), runtime.best_size(),
                runtime.best_iteration(), peak_memory(), taken, unseen.bits, unseen.rows,
                join(count_rows_by_wrong_bits(unseen, output_count)).c_str(),
                join(unseen.wrong_rows_by_bit).c_str());
    std::fflush(stdout);
}

// One search of the problem MANR_PROBLEM names ("add", the default, "mul", "absdiff", "paths", "paths5", "sort", "mulrel",
// "mulflip" or "mulmany"),
// MANR_WIDTH bits a number, by the solver MANR_SOLVER names ("tree", "dag", "gutenberg": shared syntax whose cuts may
// be rewired, MANR_WIRE_TEMPERATURE, MANR_MAX_DRAWN_WIRES and MANR_ADDED_WIRES, "kanamori": the same with `maj`, `xor3`
// and `mux` among the primitives, "lehmann": Kanamori that also proposes the smallest wire sets, "milne": the same
// among the most informative wires, "omori": Kanamori from a start model built one output at a time on minimum reducts,
// "mercalli": shared syntax that also decomposes, MANR_MAX_SPLITS pairs a level and MANR_MAX_DECOMPOSITIONS deep, or
// "aki": the shared syntax solver's moves chosen by a tree search, an iteration a move, in episodes
// MANR_MOVE_INCREMENT moves deep at first and as many more every MANR_EPISODES_PER_INCREMENT episodes, with MANR_EXPLORATION, MANR_BEST_WEIGHT,
// MANR_WIDENING_CONSTANT, MANR_WIDENING_EXPONENT and MANR_COMMIT_VISITS; its accuracy is the best model's):
// MANR_ROWS training rows and MANR_HELD held-out rows (2,000 unless set), drawn apart from them by MANR_SEED, searched
// for MANR_SECONDS of search time under MANR_BUDGET steps a row. A snapshot is printed (and the models saved) at the
// start and after every minute of search, the time it takes left out. Last comes one line: the solver, rows, seed,
// iterations, seconds, peak memory in KiB, start and final size, held-out bit and row accuracy, and a string with one
// character per held-out row, 1 where the whole row is right, for a paired test. When MANR_ITERATIONS is set (and not
// 0), the search instead stops after that many iterations, however long they take, and a line SIZES lists the model's
// size after each one: two builds that must make the same moves are compared by it, and by the models saved.
template<typename IRuntime>
void run(IRuntime& runtime, const std::vector<sample>& held, const char* solver,
         size_t rows, size_t seed, double seconds) {
    ASSERT_TRUE(runtime.start());
    const size_t start_size = runtime.size();
    const size_t capped = static_cast<size_t>(read_setting("MANR_ITERATIONS", 0));
    std::vector<size_t> sizes;
    size_t iterations = 0;
    double searched = 0;
    size_t minute = 0;
    print_snapshot(runtime, held, solver, seed, minute, searched, iterations);
    while (capped == 0 ? searched < seconds : iterations < capped) {
        const double until = capped == 0 ? std::min(seconds, 60.0 * static_cast<double>(minute + 1))
                                         : 60.0 * static_cast<double>(minute + 1);
        const auto began = std::chrono::steady_clock::now();
        while (searched + std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() < until) {
            if (capped != 0 && iterations == capped) break;
            runtime.search(1);
            ++iterations;
            if (capped != 0) sizes.push_back(runtime.size());
        }
        searched += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        ++minute;
        print_snapshot(runtime, held, solver, seed, minute, searched, iterations);
    }
    if (capped != 0) std::printf("SIZES %s\n", join(sizes).c_str());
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
    const char* const problem_name = std::getenv("MANR_PROBLEM");
    const std::string problem = problem_name == nullptr ? "add" : problem_name;
    const size_t rows = static_cast<size_t>(read_setting("MANR_ROWS", 3000));
    const size_t seed = static_cast<size_t>(read_setting("MANR_SEED", 1));
    const double seconds = read_setting("MANR_SECONDS", 60);
    const size_t held_count = static_cast<size_t>(read_setting("MANR_HELD", 2000));
    // Every input, shuffled, when there are few enough to list (so a run is the same as before); otherwise distinct
    // inputs drawn at random, as many as are needed.
    std::vector<uint64_t> numbers;
    const size_t drawn_bits = count_drawn_bits(problem, width);
    ASSERT_LT(drawn_bits, 64u);
    const uint64_t row_count = uint64_t{1} << drawn_bits;
    std::mt19937_64 shuffle(seed);
    const bool listed = drawn_bits <= 24;
    for (uint64_t number = 0; listed && number < row_count; ++number) numbers.push_back(number);
    if (listed) std::shuffle(numbers.begin(), numbers.end(), shuffle);
    std::unordered_set<uint64_t> taken;
    while (!listed && numbers.size() < rows + held_count) {
        const uint64_t drawn = shuffle() & (row_count - 1);
        if (taken.insert(drawn).second) numbers.push_back(drawn);
    }
    ASSERT_GE(numbers.size(), rows + held_count);
    std::vector<sample> held;
    for (size_t index = 0; index < held_count; ++index) held.push_back(make_row(numbers[index], width, problem));
    std::vector<sample> shown;
    for (size_t index = held_count; index < held_count + rows; ++index)
        shown.push_back(make_row(numbers[index], width, problem));
    const richter_settings settings = make_settings(seed);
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
    if (solver == "gutenberg") {
        const richter_gutenberg_settings gutenberg_settings{
            .dag = dag_settings,
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .max_drawn_wires =
                static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
            .added_wires = static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))};
        richter_gutenberg_runtime runtime(shown, gutenberg_settings);
        run(runtime, held, "gutenberg", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "omori") {
        const richter_gutenberg_settings omori_settings{
            .dag = dag_settings,
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .max_drawn_wires =
                static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
            .added_wires = static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))};
        richter_omori_runtime runtime(shown, omori_settings);
        run(runtime, held, "omori", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "wiechert") {
        const richter_wiechert_settings wiechert_settings{
            .gutenberg = {.dag = dag_settings,
                          .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
                          .max_drawn_wires =
                              static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
                          .added_wires =
                              static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))},
            .hot_temperature = read_setting("MANR_HOT_TEMPERATURE", 2.0),
            .hot_growing_law_permille = static_cast<size_t>(read_setting("MANR_HOT_GROWING_PERMILLE", 200)),
            .hot_moves = static_cast<size_t>(read_setting("MANR_HOT_MOVES", 20000)),
            .cooling_moves = static_cast<size_t>(read_setting("MANR_COOLING_MOVES", 30000)),
            .decay_permille = static_cast<size_t>(read_setting("MANR_DECAY_PERMILLE", 800))};
        richter_wiechert_runtime runtime(shown, wiechert_settings);
        run(runtime, held, "wiechert", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "mallet") {
        const richter_mallet_settings mallet_settings{
            .gutenberg = {.dag = dag_settings,
                          .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
                          .max_drawn_wires =
                              static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
                          .added_wires =
                              static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))},
            .deliberate_cuts =
                static_cast<size_t>(read_setting("MANR_DELIBERATE_CUTS", k_core_default_deliberate_cuts))};
        richter_mallet_runtime runtime(shown, mallet_settings);
        run(runtime, held, "mallet", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "oldham") {
        const richter_oldham_settings oldham_settings{
            .mallet = {.gutenberg = {.dag = dag_settings,
                          .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
                          .max_drawn_wires =
                              static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
                          .added_wires =
                              static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))},
            .deliberate_cuts =
                static_cast<size_t>(read_setting("MANR_DELIBERATE_CUTS", k_core_default_deliberate_cuts))},
            .max_wire_set_size = static_cast<size_t>(read_setting("MANR_MAX_WIRE_SET_SIZE", k_core_default_max_wire_set_size)),
            .wire_pool_size = static_cast<size_t>(read_setting("MANR_WIRE_POOL_SIZE", k_core_default_wire_pool_size)),
            .max_wire_set_tries =
                static_cast<size_t>(read_setting("MANR_MAX_WIRE_SET_TRIES", k_core_default_max_wire_set_tries))};
        richter_oldham_runtime runtime(shown, oldham_settings);
        run(runtime, held, "oldham", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "benioff") {
        // Helper moves are a quarter of the moves and reuse a fifth of those, so a helper is created in a fifth of
        // the moves.
        richter_dag_settings benioff_dag_settings = dag_settings;
        benioff_dag_settings.richter.helper_permille = static_cast<size_t>(read_setting("MANR_HELPER_PERMILLE", 250));
        const richter_benioff_settings benioff_settings{
            .dag = benioff_dag_settings,
            .reuse_permille = static_cast<size_t>(read_setting("MANR_REUSE_PERMILLE", 200)),
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .checkpoint_interval = static_cast<size_t>(read_setting("MANR_CHECKPOINT_INTERVAL", 100)),
            .checkpoint_capacity =
                static_cast<size_t>(read_setting("MANR_CHECKPOINT_CAPACITY", k_core_default_checkpoint_capacity)),
            .backtrack_tolerance = static_cast<size_t>(read_setting("MANR_BACKTRACK_TOLERANCE", 20)),
            .partner_samples = static_cast<size_t>(read_setting("MANR_PARTNER_SAMPLES", 100))};
        richter_benioff_runtime runtime(shown, benioff_settings);
        run(runtime, held, "benioff", rows, seed, seconds);
        return;
    }
    if (solver == "aki") {
        const richter_aki_settings aki_settings{
            .dag = dag_settings,
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .monte_carlo = {.seed = seed + 1000003,
                            .exploration_constant = read_setting("MANR_EXPLORATION", 1.0),
                            .best_weight = read_setting("MANR_BEST_WEIGHT", 0.5),
                            .widening_constant = read_setting("MANR_WIDENING_CONSTANT", 1.0),
                            .widening_exponent = read_setting("MANR_WIDENING_EXPONENT", 0.5),
                            .commit_visits = static_cast<size_t>(read_setting("MANR_COMMIT_VISITS", 32))},
            .move_increment = static_cast<size_t>(read_setting("MANR_MOVE_INCREMENT", 100)),
            .episodes_per_increment = static_cast<size_t>(read_setting("MANR_EPISODES_PER_INCREMENT", 10))};
        richter_aki_runtime runtime(shown, aki_settings);
        run(runtime, held, "aki", rows, seed, seconds);
        return;
    }
    if (solver == "kanamori") {
        const richter_gutenberg_settings kanamori_settings{
            .dag = dag_settings,
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .max_drawn_wires =
                static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
            .added_wires = static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))};
        richter_kanamori_runtime runtime(shown, kanamori_settings);
        run(runtime, held, "kanamori", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "lehmann") {
        const richter_gutenberg_settings lehmann_settings{
            .dag = dag_settings,
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .max_drawn_wires =
                static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
            .added_wires = static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))};
        richter_lehmann_runtime runtime(shown, lehmann_settings);
        run(runtime, held, "lehmann", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "milne") {
        const richter_gutenberg_settings milne_settings{
            .dag = dag_settings,
            .wire_temperature = read_setting("MANR_WIRE_TEMPERATURE", 2.0),
            .max_drawn_wires =
                static_cast<size_t>(read_setting("MANR_MAX_DRAWN_WIRES", k_core_default_max_drawn_wires)),
            .added_wires = static_cast<size_t>(read_setting("MANR_ADDED_WIRES", k_core_default_added_wires))};
        richter_milne_runtime runtime(shown, milne_settings);
        run(runtime, held, "milne", rows, seed, seconds);
        std::printf("REWIRED %zu WRITTEN %zu\n", runtime.rewired(), runtime.rewired_written());
        return;
    }
    if (solver == "mercalli") {
        const richter_mercalli_settings mercalli_settings{
            .dag = dag_settings,
            .max_splits = static_cast<size_t>(read_setting("MANR_MAX_SPLITS", k_boolean_default_max_splits)),
            .max_decompositions = static_cast<size_t>(
                read_setting("MANR_MAX_DECOMPOSITIONS", k_boolean_default_max_decompositions))};
        richter_mercalli_runtime runtime(shown, mercalli_settings);
        run(runtime, held, "mercalli", rows, seed, seconds);
        return;
    }
    richter_dag_runtime runtime(shown, dag_settings);
    run(runtime, held, "dag", rows, seed, seconds);
}

TEST_F(RichterDagComparison, APathsRowIsEveryShortestDistanceThroughTheOtherCities) {
    // Roads (0,1)=7, (0,2)=1, (0,3)=6, (1,2)=2, (1,3)=7, (2,3)=3 on three bits: 0 to 1 is 3 through 2, 0 to 3 is 4
    // through 2, 1 to 3 is 5 through 2; the rest are their roads.
    const uint64_t lengths[6] = {7, 1, 6, 2, 7, 3};
    uint64_t number = 0;
    for (size_t road = 0; road < 6; ++road) number |= lengths[road] << (3 * road);
    const sample shortest = make_row(number, 3, "paths");
    ASSERT_EQ(shortest.inputs.size(), 18u);
    const uint64_t expected[6] = {3, 1, 4, 2, 5, 3};
    std::vector<bool> outputs;
    for (const uint64_t distance : expected)
        for (size_t bit = 0; bit < 3; ++bit) outputs.push_back(((distance >> bit) & 1) == 1);
    EXPECT_EQ(shortest.outputs, outputs);
}

TEST_F(RichterDagComparison, AFiveCityPathsRowFindsRoutesThroughSeveralCities) {
    // Roads on four bits, every one 15 but (0,1)=1, (1,2)=1, (2,3)=1, (3,4)=1: a chain, so 0 to 4 is 4 through 1, 2
    // and 3, and any two cities are as far apart as they are along the chain.
    const std::vector<std::array<size_t, 2>> roads{{0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 2},
                                                   {1, 3}, {1, 4}, {2, 3}, {2, 4}, {3, 4}};
    uint64_t number = 0;
    for (size_t road = 0; road < roads.size(); ++road) {
        const bool chained = roads[road][1] == roads[road][0] + 1;
        number |= uint64_t{chained ? 1u : 15u} << (4 * road);
    }
    const sample shortest = make_row(number, 4, "paths5");
    ASSERT_EQ(shortest.inputs.size(), 40u);
    std::vector<bool> outputs;
    for (const std::array<size_t, 2>& road : roads)
        for (size_t bit = 0; bit < 4; ++bit) outputs.push_back((((road[1] - road[0]) >> bit) & 1) == 1);
    EXPECT_EQ(shortest.outputs, outputs);
}

TEST_F(RichterDagComparison, AnAbsdiffRowIsTheDistanceBetweenTheTwoNumbers) {
    // 3 and 5 on three bits: |3 - 5| = 2, as three bits.
    const sample distance = make_row(3 + 5 * 8, 3, "absdiff");
    EXPECT_EQ(distance.inputs, (std::vector<bool>{true, true, false, true, false, true}));
    EXPECT_EQ(distance.outputs, (std::vector<bool>{false, true, false}));
}

TEST_F(RichterDagComparison, ARowIsTheSumOrTheProductLeastSignificantBitFirst) {
    // 3 + 5 * 8 on three bits: the left number 3, the right 5.
    const sample summed = make_row(3 + 5 * 8, 3, "add");
    EXPECT_EQ(summed.inputs, (std::vector<bool>{true, true, false, true, false, true}));
    EXPECT_EQ(summed.outputs, (std::vector<bool>{false, false, false, true}));
    EXPECT_EQ(make_row(3 + 5 * 8, 3, "mul").outputs, (std::vector<bool>{true, true, true, true, false, false}));
}

TEST_F(RichterDagComparison, ASortingRowIsTheFourNumbersSmallestFirst) {
    // 5, 1, 7, 1 on three bits, the first lowest: 1, 1, 5, 7.
    const sample sorted = make_row(5 + 1 * 8 + 7 * 64 + 1 * 512, 3, "sort");
    EXPECT_EQ(sorted.inputs.size(), 12u);
    EXPECT_EQ(sorted.outputs, (std::vector<bool>{true, false, false, true, false, false,
                                                 true, false, true, true, true, true}));
}

TEST_F(RichterDagComparison, AMultiplyingRelationRowIsItsThreeNumbersAndWhetherTheFirstTwoMultiplyToTheThird) {
    // 3 and 5 drawn on three bits: the first two numbers are three bits each, the third six.
    const sample asked = make_row(3 + 5 * 8, 3, "mulrel");
    const std::array<uint64_t, 3> numbers = make_triple(3, 5, 3);
    ASSERT_EQ(asked.inputs.size(), 12u);
    std::array<uint64_t, 3> read{0, 0, 0};
    for (size_t index = 0; index < 12; ++index) {
        const size_t place = index < 3 ? 0 : index < 6 ? 1 : 2;
        const size_t offset = place == 0 ? 0 : place == 1 ? 3 : 6;
        read[place] |= uint64_t{asked.inputs[index]} << (index - offset);
    }
    EXPECT_EQ(read, numbers);
    EXPECT_EQ(asked.outputs, (std::vector<bool>{numbers[0] * numbers[1] == numbers[2]}));
}

TEST_F(RichterDagComparison, AQuarterOfTheMultiplyingRelationRowsHoldAndTheRestAreOneBitOffOrHaveANumberReplaced) {
    // Over every pair of 6-bit numbers: a changed row differs from the drawn pair and its product in one number, which
    // fits its width; one bit off in all 24 bits on three eighths of the rows, and a number replaced on the rest.
    std::array<size_t, 3> replaced{0, 0, 0};
    size_t holding = 0;
    size_t one_bit_off = 0;
    for (uint64_t left = 0; left < 64; ++left)
        for (uint64_t right = 0; right < 64; ++right) {
            const std::array<uint64_t, 3> numbers = make_triple(left, right, 6);
            const std::array<uint64_t, 3> drawn{left, right, left * right};
            size_t differing = 0;
            size_t differing_bits = 0;
            size_t place_changed = 0;
            for (size_t place = 0; place < 3; ++place) {
                if (numbers[place] == drawn[place]) continue;
                ++differing;
                differing_bits += static_cast<size_t>(__builtin_popcountll(numbers[place] ^ drawn[place]));
                place_changed = place;
            }
            EXPECT_LE(differing, 1u);
            EXPECT_LT(numbers[0], 64u);
            EXPECT_LT(numbers[1], 64u);
            EXPECT_LT(numbers[2], uint64_t{1} << 12);
            holding += differing == 0 ? 1 : 0;
            one_bit_off += differing_bits == 1 ? 1 : 0;
            replaced[place_changed] += differing_bits > 1 ? 1 : 0;
        }
    // A replaced number is itself one bit off by chance: 6 of the 63 other 6-bit numbers, 12 of the 4,095 other
    // 12-bit ones.
    const double first_off = 6.0 / 63;
    const double product_off = 12.0 / 4095;
    EXPECT_NEAR(static_cast<double>(holding) / 4096, 0.25, 0.03);
    EXPECT_NEAR(static_cast<double>(one_bit_off) / 4096, 0.375 + 0.125 * (2 * first_off + product_off), 0.03);
    EXPECT_NEAR(static_cast<double>(replaced[0]) / 4096, 0.125 * (1 - first_off), 0.03);
    EXPECT_NEAR(static_cast<double>(replaced[1]) / 4096, 0.125 * (1 - first_off), 0.03);
    EXPECT_NEAR(static_cast<double>(replaced[2]) / 4096, 0.125 * (1 - product_off), 0.03);
}

TEST_F(RichterDagComparison, HalfTheFlippedRelationRowsHoldAndTheRestAreOneBitOffAnywhere) {
    // Over every pair of 6-bit numbers: a changed row differs from the drawn pair and its product in one bit of the 24.
    std::array<size_t, 3> flipped{0, 0, 0};
    size_t holding = 0;
    for (uint64_t left = 0; left < 64; ++left)
        for (uint64_t right = 0; right < 64; ++right) {
            const std::array<uint64_t, 3> numbers = make_flipped_triple(left, right, 6);
            const std::array<uint64_t, 3> drawn{left, right, left * right};
            size_t differing_bits = 0;
            for (size_t place = 0; place < 3; ++place) {
                const size_t bits = static_cast<size_t>(__builtin_popcountll(numbers[place] ^ drawn[place]));
                differing_bits += bits;
                flipped[place] += bits;
            }
            EXPECT_LE(differing_bits, 1u);
            EXPECT_LT(numbers[0], 64u);
            EXPECT_LT(numbers[1], 64u);
            EXPECT_LT(numbers[2], uint64_t{1} << 12);
            holding += differing_bits == 0 ? 1 : 0;
        }
    EXPECT_NEAR(static_cast<double>(holding) / 4096, 0.5, 0.03);
    EXPECT_NEAR(static_cast<double>(flipped[0]) / 4096, 0.5 * 6 / 24, 0.03);
    EXPECT_NEAR(static_cast<double>(flipped[1]) / 4096, 0.5 * 6 / 24, 0.03);
    EXPECT_NEAR(static_cast<double>(flipped[2]) / 4096, 0.5 * 12 / 24, 0.03);
}

TEST_F(RichterDagComparison, AFlippedRelationRowIsItsThreeNumbersAndWhetherTheFirstTwoMultiplyToTheThird) {
    const sample asked = make_row(3 + 5 * 8, 3, "mulflip");
    const std::array<uint64_t, 3> numbers = make_flipped_triple(3, 5, 3);
    ASSERT_EQ(asked.inputs.size(), 12u);
    std::array<uint64_t, 3> read{0, 0, 0};
    for (size_t index = 0; index < 12; ++index) {
        const size_t place = index < 3 ? 0 : index < 6 ? 1 : 2;
        const size_t offset = place == 0 ? 0 : place == 1 ? 3 : 6;
        read[place] |= uint64_t{asked.inputs[index]} << (index - offset);
    }
    EXPECT_EQ(read, numbers);
    EXPECT_EQ(asked.outputs, (std::vector<bool>{numbers[0] * numbers[1] == numbers[2]}));
}

TEST_F(RichterDagComparison, RowsAreCountedByTheirWrongBitsAndMarkedWhereWhollyRight) {
    const accuracy measured{.bits = 0.75, .rows = 0.5, .wrong_bits_by_row = {0, 2, 1, 0}, .wrong_rows_by_bit = {}};
    EXPECT_EQ(count_rows_by_wrong_bits(measured, 3), (std::vector<size_t>{2, 1, 1, 0}));
    EXPECT_EQ(mark_right_rows(measured), "1001");
}

// What a snapshot reports from one run over all the held-out rows must be what running each row alone gives: on a
// three-bit adder trained on 24 of its 64 rows, both searches' start models are wrong somewhere on the other 40.
TEST_F(RichterDagComparison, ASnapshotsCountsAgreeWithEvaluatingEachHeldOutRowAlone) {
    std::vector<sample> shown;
    std::vector<sample> held;
    for (uint64_t number = 0; number < 64; ++number)
        (number % 8 < 3 ? shown : held).push_back(make_row(number * 37 % 64, 3, "add"));
    richter_runtime tree(shown, make_settings(1));
    richter_dag_runtime dag(shown, richter_dag_settings{.richter = make_settings(1),
                                                        .merge_permille = k_core_default_merge_permille});
    ASSERT_TRUE(tree.start());
    ASSERT_TRUE(dag.start());
    const std::vector<accuracy> measured{tree.measure_accuracy(held), dag.measure_accuracy(held)};
    std::vector<std::vector<accuracy>> alone(2);
    for (const sample& row : held) {
        alone[0].push_back(tree.measure_accuracy(std::vector<sample>{row}));
        alone[1].push_back(dag.measure_accuracy(std::vector<sample>{row}));
    }
    for (size_t solver = 0; solver < 2; ++solver) {
        ASSERT_EQ(measured[solver].wrong_bits_by_row.size(), held.size());
        std::vector<size_t> wrong_rows_by_bit(4, 0);
        size_t wrong_bits = 0;
        for (size_t row = 0; row < held.size(); ++row) {
            const accuracy& single = alone[solver][row];
            EXPECT_EQ(measured[solver].wrong_bits_by_row[row], single.wrong_bits_by_row.front()) << "row " << row;
            wrong_bits += single.wrong_bits_by_row.front();
            for (size_t bit = 0; bit < 4; ++bit) wrong_rows_by_bit[bit] += single.wrong_rows_by_bit[bit];
        }
        EXPECT_EQ(measured[solver].wrong_rows_by_bit, wrong_rows_by_bit);
        EXPECT_GT(wrong_bits, 0u);
        EXPECT_DOUBLE_EQ(measured[solver].bits, 1.0 - static_cast<double>(wrong_bits) / (4.0 * held.size()));
        const std::vector<size_t> counts = count_rows_by_wrong_bits(measured[solver], 4);
        EXPECT_EQ(std::accumulate(counts.begin(), counts.end(), size_t{0}), held.size());
        EXPECT_DOUBLE_EQ(measured[solver].rows, static_cast<double>(counts.front()) / held.size());
    }
}

TEST_F(RichterDagComparison, HalfTheManyBitRelationRowsHoldAndTheRestFlipOneToTwelveBitsAndNeverHold) {
    // Over every pair of 6-bit numbers: a changed row differs from the drawn pair and its product in 1 to 12 bits,
    // every count turns up, and its first two numbers never multiply to its third.
    std::array<size_t, k_most_flipped_bits + 1> by_count{};
    size_t holding = 0;
    for (uint64_t left = 0; left < 64; ++left)
        for (uint64_t right = 0; right < 64; ++right) {
            const std::array<uint64_t, 3> numbers = make_perturbed_triple(left, right, 6);
            const std::array<uint64_t, 3> drawn{left, right, left * right};
            EXPECT_LT(numbers[0], 64u);
            EXPECT_LT(numbers[1], 64u);
            EXPECT_LT(numbers[2], 4096u);
            size_t differing_bits = 0;
            for (size_t place = 0; place < 3; ++place)
                differing_bits += static_cast<size_t>(__builtin_popcountll(numbers[place] ^ drawn[place]));
            if (differing_bits == 0) {
                ++holding;
                continue;
            }
            ASSERT_LE(differing_bits, k_most_flipped_bits);
            ++by_count[differing_bits];
            EXPECT_NE(numbers[0] * numbers[1], numbers[2]) << left << " " << right;
            const sample asked = make_row(left | (right << 6), 6, "mulmany");
            EXPECT_EQ(asked.outputs, (std::vector<bool>{false}));
        }
    EXPECT_GT(holding, 4096u * 45 / 100);
    EXPECT_LT(holding, 4096u * 55 / 100);
    for (size_t count = 1; count <= k_most_flipped_bits; ++count) EXPECT_GT(by_count[count], 100u) << count;
}

TEST_F(RichterDagComparison, AManyBitRelationRowThatHoldsSaysSo) {
    size_t checked = 0;
    for (uint64_t number = 0; number < 4096; ++number) {
        const sample asked = make_row(number, 6, "mulmany");
        uint64_t left = 0;
        uint64_t right = 0;
        uint64_t product = 0;
        for (size_t index = 0; index < 6; ++index) left |= uint64_t{asked.inputs[index]} << index;
        for (size_t index = 0; index < 6; ++index) right |= uint64_t{asked.inputs[6 + index]} << index;
        for (size_t index = 0; index < 12; ++index) product |= uint64_t{asked.inputs[12 + index]} << index;
        ASSERT_EQ(asked.inputs.size(), 24u);
        EXPECT_EQ(asked.outputs, (std::vector<bool>{left * right == product})) << number;
        checked += asked.outputs.front() ? 1 : 0;
    }
    EXPECT_GT(checked, 0u);
}
