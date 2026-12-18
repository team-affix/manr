#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_runtime.hpp"
#include "value_objects/richter_settings.hpp"
#include "value_objects/sample.hpp"

namespace {

// A hidden function from input bits to output bits, as the user would encode it before modeling.
using target_t = std::function<std::vector<bool>(const std::vector<bool>&)>;

struct problem {
    std::string name;
    size_t input_count;
    target_t target;
};

// Reads the bits [from, from + count) as an unsigned number, least significant first.
uint64_t read_number(const std::vector<bool>& bits, size_t from, size_t count) {
    uint64_t number = 0;
    for (size_t index = 0; index < count; ++index)
        number |= static_cast<uint64_t>(bits[from + index]) << index;
    return number;
}

// Writes a number as `count` bits, least significant first.
std::vector<bool> write_number(uint64_t number, size_t count) {
    std::vector<bool> bits;
    for (size_t index = 0; index < count; ++index)
        bits.push_back(((number >> index) & 1) == 1);
    return bits;
}

std::vector<problem> make_problems() {
    std::vector<problem> problems;
    for (const size_t width : {4, 6, 8})
        problems.push_back({"parity" + std::to_string(width), width, [](const std::vector<bool>& in) {
                                bool odd = false;
                                for (const bool bit : in) odd = odd != bit;
                                return std::vector<bool>{odd};
                            }});
    for (const size_t width : {3, 5, 7})
        problems.push_back({"majority" + std::to_string(width), width, [width](const std::vector<bool>& in) {
                                size_t ones = 0;
                                for (const bool bit : in) ones += bit ? 1 : 0;
                                return std::vector<bool>{2 * ones > width};
                            }});
    problems.push_back({"mux4", 6, [](const std::vector<bool>& in) {
                            return std::vector<bool>{in[2 + read_number(in, 0, 2)]};
                        }});
    problems.push_back({"mux8", 11, [](const std::vector<bool>& in) {
                            return std::vector<bool>{in[3 + read_number(in, 0, 3)]};
                        }});
    for (const size_t width : {2, 3, 4})
        problems.push_back({"adder" + std::to_string(width), 2 * width, [width](const std::vector<bool>& in) {
                                return write_number(read_number(in, 0, width) + read_number(in, width, width),
                                                    width + 1);
                            }});
    for (const size_t width : {2, 3, 4, 5})
        problems.push_back({"multiplier" + std::to_string(width), 2 * width, [width](const std::vector<bool>& in) {
                                return write_number(read_number(in, 0, width) * read_number(in, width, width),
                                                    2 * width);
                            }});
    for (const size_t width : {3, 4})
        problems.push_back({"less_than" + std::to_string(width), 2 * width, [width](const std::vector<bool>& in) {
                                return std::vector<bool>{read_number(in, 0, width) < read_number(in, width, width)};
                            }});
    problems.push_back({"equal4", 8, [](const std::vector<bool>& in) {
                            return std::vector<bool>{read_number(in, 0, 4) == read_number(in, 4, 4)};
                        }});
    problems.push_back({"increment5", 5, [](const std::vector<bool>& in) {
                            return write_number(read_number(in, 0, 5) + 1, 5);
                        }});
    problems.push_back({"popcount6", 6, [](const std::vector<bool>& in) {
                            size_t ones = 0;
                            for (const bool bit : in) ones += bit ? 1 : 0;
                            return write_number(ones, 3);
                        }});
    problems.push_back({"gray5", 5, [](const std::vector<bool>& in) {
                            const uint64_t number = read_number(in, 0, 5);
                            return write_number(number ^ (number >> 1), 5);
                        }});
    problems.push_back({"decoder3", 3, [](const std::vector<bool>& in) {
                            return write_number(uint64_t{1} << read_number(in, 0, 3), 8);
                        }});
    problems.push_back({"max3", 6, [](const std::vector<bool>& in) {
                            const uint64_t left = read_number(in, 0, 3);
                            const uint64_t right = read_number(in, 3, 3);
                            return write_number(left > right ? left : right, 3);
                        }});
    problems.push_back({"leading_zeros4", 4, [](const std::vector<bool>& in) {
                            uint64_t zeros = 0;
                            for (size_t index = 4; index > 0 && !in[index - 1]; --index) ++zeros;
                            return write_number(zeros, 3);
                        }});
    return problems;
}

// How long each problem is searched, and the share of its truth table shown, from the environment when set.
double read_setting(const char* name, double fallback) {
    const char* const value = std::getenv(name);
    return value == nullptr ? fallback : std::atof(value);
}

struct RichterBenchmark : public ::testing::Test {};

}

// Every problem: train on a random share of its truth table, search for a while, and report how the size and the
// accuracy on the held-out rest change. Not a pass/fail gate: it measures how general the models become.
TEST_F(RichterBenchmark, ReportsSizeAndHeldOutAccuracyOverTime) {
    const double seconds = read_setting("MANR_SECONDS", 20.0);
    const double shown_share = read_setting("MANR_SHOWN", 0.75);
    const size_t rounds = 10;
    std::printf("%-15s %3s %3s %5s %5s | %6s %6s | %6s %6s | %6s %6s | %s\n", "problem", "in", "out", "shown",
                "held", "start", "best", "bits0", "bits", "rows0", "rows", "held-out bits right per round");
    // MANR_ONLY, when set, keeps the problems whose name starts with it.
    const char* const only = std::getenv("MANR_ONLY");
    for (const problem& solved : make_problems()) {
        if (only != nullptr && solved.name.rfind(only, 0) != 0) continue;
        std::mt19937_64 shuffle(7);
        std::vector<sample> table;
        for (uint64_t number = 0; number < (uint64_t{1} << solved.input_count); ++number) {
            const std::vector<bool> inputs = write_number(number, solved.input_count);
            table.push_back(sample{.inputs = inputs, .outputs = solved.target(inputs)});
        }
        std::shuffle(table.begin(), table.end(), shuffle);
        const size_t shown_count = static_cast<size_t>(shown_share * static_cast<double>(table.size()));
        const std::vector<sample> shown(table.begin(), table.begin() + shown_count);
        const std::vector<sample> held(table.begin() + shown_count, table.end());
        const richter_settings settings{
            .seed = 1,
            .law_permille = static_cast<size_t>(read_setting("MANR_LAW_PERMILLE", k_core_default_law_permille)),
            .growing_law_permille =
                static_cast<size_t>(read_setting("MANR_GROWING_PERMILLE", 200)),
            .helper_permille =
                static_cast<size_t>(read_setting("MANR_HELPER_PERMILLE", k_core_default_helper_permille)),
            .temperature = read_setting("MANR_TEMPERATURE", 2.0),
            .max_enumerated = static_cast<size_t>(read_setting("MANR_ENUMERATED", k_boolean_default_max_candidates)),
            .max_enumerated_size = k_boolean_default_max_size,
            .max_fits = static_cast<size_t>(read_setting("MANR_FITS", k_boolean_default_max_fits)),
            .max_wirings = k_boolean_default_max_wirings,
            .random_terms = static_cast<size_t>(read_setting("MANR_RANDOM_TERMS", k_boolean_default_random_terms)),
            .random_term_children_permille =
                static_cast<size_t>(read_setting("MANR_RANDOM_TERM_CHILDREN_PERMILLE", 500)),
            .cut_max_root_weight = static_cast<size_t>(read_setting("MANR_CUT_MAX_ROOT_WEIGHT", 16)),
            .cut_whole_subtree_permille = static_cast<size_t>(read_setting("MANR_CUT_WHOLE_PERMILLE", 50)),
            .cut_stop_permille = static_cast<size_t>(read_setting("MANR_CUT_STOP_PERMILLE", 500)),
            .cut_child_mean_permille = static_cast<size_t>(read_setting("MANR_CUT_CHILD_MEAN_PERMILLE", 1500)),
            .cut_max_depth = static_cast<size_t>(read_setting("MANR_CUT_MAX_DEPTH", 6)),
            .budget = k_core_default_budget};
        richter_runtime runtime(shown, settings);
        if (!runtime.start()) {
            std::printf("%-15s no start\n", solved.name.c_str());
            continue;
        }
        const size_t start_size = runtime.size();
        const accuracy start_accuracy = runtime.measure_accuracy(held);
        std::string curve;
        accuracy reached = start_accuracy;
        const auto began = std::chrono::steady_clock::now();
        for (size_t round = 0; round < rounds; ++round) {
            const auto until = began + std::chrono::duration<double>(seconds * static_cast<double>(round + 1) /
                                                                     static_cast<double>(rounds));
            while (std::chrono::steady_clock::now() < until)
                runtime.search(1);
            reached = runtime.measure_accuracy(held);
            char point[16];
            std::snprintf(point, sizeof(point), " %.2f", reached.bits);
            curve += point;
        }
        EXPECT_DOUBLE_EQ(runtime.measure_accuracy(shown).rows, 1.0) << solved.name;
        std::printf("%-15s %3zu %3zu %5zu %5zu | %6zu %6zu | %6.3f %6.3f | %6.3f %6.3f |%s\n", solved.name.c_str(),
                    solved.input_count, solved.target(table.front().inputs).size(), shown.size(), held.size(),
                    start_size, runtime.best_size(), start_accuracy.bits, reached.bits, start_accuracy.rows,
                    reached.rows, curve.c_str());
        std::fflush(stdout);
        if (std::getenv("MANR_PRINT") != nullptr) std::printf("%s\n", runtime.best_printed().c_str());
    }
}
