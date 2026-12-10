#include <algorithm>
#include <any>
#include <chrono>
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <typeindex>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_core_runtime.hpp"
#include "runtime/richter_eager_runtime.hpp"
#include "runtime/richter_greedy_runtime.hpp"
#include "value_objects/example.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

using inputs_t = std::vector<std::any>;
using target_t = std::function<std::any(const inputs_t&)>;

// One problem: a hidden function, the inputs it is shown on, the inputs held out, and the size of a model a person
// would write (the reference size). Solved means every held-out output is right.
struct problem {
    std::string name;
    std::vector<std::type_index> input_types;
    std::type_index output_type;
    target_t target;
    std::vector<inputs_t> shown;
    std::vector<inputs_t> held_out;
    size_t reference_size;
};

std::any I(long long value) { return std::any(integer(value)); }
std::any B(bool value) { return std::any(value); }
std::any L(integer_list value) { return std::any(std::move(value)); }
std::any T(std::string value) { return std::any(std::move(value)); }
long long i(const std::any& value) { return static_cast<long long>(std::any_cast<const integer&>(value)); }
bool b(const std::any& value) { return std::any_cast<bool>(value); }
const integer_list& l(const std::any& value) { return std::any_cast<const integer_list&>(value); }
const std::string& t(const std::any& value) { return std::any_cast<const std::string&>(value); }

std::type_index integer_index = typeid(integer);
std::type_index boolean_index = typeid(bool);
std::type_index list_index = typeid(integer_list);
std::type_index text_index = typeid(std::string);
std::type_index tree_index = typeid(integer_tree);

std::any Tr(integer_tree value) { return std::any(std::move(value)); }
const integer_tree& tr(const std::any& value) { return std::any_cast<const integer_tree&>(value); }
integer_tree node(integer_tree left, long long value, integer_tree right) {
    return integer_tree{.node = std::make_shared<const integer_tree_node>(
                            integer_tree_node{.value = integer(value), .left = left, .right = right})};
}
bool same_tree(const integer_tree& left, const integer_tree& right) {
    if (left.node == nullptr || right.node == nullptr) return left.node == right.node;
    return left.node->value == right.node->value && same_tree(left.node->left, right.node->left) &&
           same_tree(left.node->right, right.node->right);
}
// A random tree of `size` nodes: the root splits the rest between its subtrees at random.
integer_tree random_tree(std::mt19937& generator, int size) {
    if (size == 0) return integer_tree{.node = nullptr};
    std::uniform_int_distribution<int> values(-5, 9);
    std::uniform_int_distribution<int> lefts(0, size - 1);
    const int value = values(generator);
    const int left = lefts(generator);
    integer_tree left_tree = random_tree(generator, left);
    return node(left_tree, value, random_tree(generator, size - 1 - left));
}
// The empty tree and `count - 1` random trees of `from` to `to` nodes.
std::vector<inputs_t> trees(unsigned seed, size_t count, int from, int to) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> sizes(from, to);
    std::vector<inputs_t> made{{Tr(integer_tree{.node = nullptr})}};
    while (made.size() < count) made.push_back({Tr(random_tree(generator, sizes(generator)))});
    return made;
}

std::vector<inputs_t> integers_1(long long from, long long to) {
    std::vector<inputs_t> made;
    for (long long x = from; x <= to; ++x) made.push_back({I(x)});
    return made;
}
std::vector<inputs_t> integers_2(long long from, long long to) {
    std::vector<inputs_t> made;
    for (long long x = from; x <= to; ++x)
        for (long long y = from; y <= to; ++y) made.push_back({I(x), I(y)});
    return made;
}
std::vector<inputs_t> integers_3(long long from, long long to) {
    std::vector<inputs_t> made;
    for (long long x = from; x <= to; ++x)
        for (long long y = from; y <= to; ++y)
            for (long long z = from; z <= to; ++z) made.push_back({I(x), I(y), I(z)});
    return made;
}
std::vector<inputs_t> booleans(size_t count) {
    std::vector<inputs_t> made;
    for (size_t bits = 0; bits < (size_t(1) << count); ++bits) {
        inputs_t row;
        for (size_t index = 0; index < count; ++index) row.push_back(B(((bits >> index) & 1) == 1));
        made.push_back(row);
    }
    return made;
}
std::vector<inputs_t> lists(unsigned seed, size_t count) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> lengths(0, 5);
    std::uniform_int_distribution<int> values(-5, 9);
    std::vector<inputs_t> made{{L({})}};
    while (made.size() < count) {
        integer_list made_list;
        const int length = lengths(generator);
        for (int index = 0; index < length; ++index) made_list.push_back(integer(values(generator)));
        made.push_back({L(made_list)});
    }
    return made;
}
std::vector<inputs_t> list_pairs(unsigned seed, size_t count) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> lengths(0, 5);
    std::uniform_int_distribution<int> values(-5, 9);
    std::vector<inputs_t> made{{L({}), L({})}};
    while (made.size() < count) {
        integer_list left;
        integer_list right;
        const int length = lengths(generator);
        for (int index = 0; index < length; ++index) {
            left.push_back(integer(values(generator)));
            right.push_back(integer(values(generator)));
        }
        made.push_back({L(left), L(right)});
    }
    return made;
}
integer_list sorted(integer_list list) {
    std::sort(list.begin(), list.end());
    return list;
}
integer_list differences(const integer_list& list) {
    integer_list made;
    for (size_t index = 1; index < list.size(); ++index) made.push_back(list[index] - list[index - 1]);
    return made;
}
std::vector<inputs_t> texts() {
    std::vector<inputs_t> made;
    for (const char* word : {"", "a", "ab", "hey", "abc", "hello", "Mixed", "x y"}) made.push_back({T(word)});
    return made;
}

std::vector<problem> problems() {
    std::vector<problem> made;
    const auto one = integers_1(-6, 8);
    const std::vector<inputs_t> one_out{{I(-25)}, {I(17)}, {I(40)}};
    const auto two = integers_2(-3, 4);
    const std::vector<inputs_t> two_out{{I(10), I(-7)}, {I(-9), I(12)}, {I(20), I(20)}, {I(-15), I(-30)}};
    const auto three = integers_3(-2, 2);
    const std::vector<inputs_t> three_out{{I(10), I(-7), I(3)}, {I(-9), I(12), I(40)}, {I(5), I(5), I(-5)}};
    const std::vector<inputs_t> list_out{{L({7, -3, 2, 2, 8, 1})}, {L({20})}, {L({-4, -4})}};
    const std::vector<inputs_t> text_out{{T("Zebra")}, {T("qq")}, {T("long word")}};
    const auto add_one = [&](std::string name, std::vector<std::type_index> in, std::type_index out, target_t target,
                             std::vector<inputs_t> shown, std::vector<inputs_t> held_out, size_t size) {
        made.push_back(problem{name, in, out, target, shown, held_out, size});
    };
    // Integers, one input.
    add_one("square_or_shift", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) < 3 ? i(x[0]) * i(x[0]) : i(x[0]) + 10); }, one, one_out, 10);
    add_one("abs_plus_square", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::abs(i(x[0])) + i(x[0]) * i(x[0])); }, one, one_out, 11);
    add_one("distance_from_three", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::abs(i(x[0]) - 3)); }, one, one_out, 10);
    add_one("cube_minus_x", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * i(x[0]) * i(x[0]) - i(x[0])); }, one, one_out, 7);
    add_one("clamp_0_5", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::clamp(i(x[0]), 0LL, 5LL)); }, one, one_out, 11);
    add_one("sign", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) < 0 ? -1 : (i(x[0]) > 0 ? 1 : 0)); }, one, one_out, 11);
    add_one("max_of_square_and_line", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::max(i(x[0]) * i(x[0]), 2 * i(x[0]) + 3)); }, one, one_out, 16);
    // Integers, two inputs.
    add_one("twice_max_plus_one", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(2 * std::max(i(x[0]), i(x[1])) + 1); }, two, two_out, 10);
    add_one("absolute_difference", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::abs(i(x[0]) - i(x[1]))); }, two, two_out, 10);
    add_one("product_plus_sum", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * i(x[1]) + i(x[0]) + i(x[1])); }, two, two_out, 7);
    add_one("square_of_sum", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I((i(x[0]) + i(x[1])) * (i(x[0]) + i(x[1]))); }, two, two_out, 7);
    add_one("sum_of_squares", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * i(x[0]) + i(x[1]) * i(x[1])); }, two, two_out, 7);
    add_one("quadratic_form", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * i(x[0]) + i(x[1]) * i(x[1]) + i(x[0]) * i(x[1])); }, two,
            two_out, 11);
    add_one("product_or_sum", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) < i(x[1]) ? i(x[0]) * i(x[1]) : i(x[0]) + i(x[1])); }, two,
            two_out, 11);
    add_one("min_times_three_minus_max", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) {
                return I(3 * std::min(i(x[0]), i(x[1])) - std::max(i(x[0]), i(x[1])));
            },
            two, two_out, 18);
    // Integers, three inputs.
    add_one("max_of_three", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::max({i(x[0]), i(x[1]), i(x[2])})); }, three, three_out, 16);
    add_one("median_of_three", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) {
                std::vector<long long> sorted{i(x[0]), i(x[1]), i(x[2])};
                std::sort(sorted.begin(), sorted.end());
                return I(sorted[1]);
            },
            three, three_out, 26);
    add_one("product_plus_third", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * i(x[1]) + i(x[2])); }, three, three_out, 5);
    add_one("sum_times_third", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I((i(x[0]) + i(x[1])) * i(x[2])); }, three, three_out, 5);
    add_one("choose_by_sign", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) < 0 ? i(x[1]) - i(x[2]) : i(x[1]) * i(x[2])); }, three,
            three_out, 11);
    // Booleans.
    add_one("choice_of_operation", {boolean_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(b(x[0]) ? i(x[1]) + i(x[2]) : i(x[1]) * i(x[2])); },
            [] {
                std::vector<inputs_t> made_rows;
                for (bool op : {false, true})
                    for (long long y = -2; y <= 3; ++y)
                        for (long long z = -2; z <= 3; ++z) made_rows.push_back({B(op), I(y), I(z)});
                return made_rows;
            }(),
            {{B(true), I(30), I(12)}, {B(false), I(6), I(7)}}, 8);
    add_one("majority", {boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) + b(x[1]) + b(x[2]) >= 2); }, booleans(3), booleans(3), 9);
    add_one("parity_of_three", {boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) != b(x[1]) != b(x[2])); }, booleans(3), booleans(3), 5);
    add_one("multiplexer", {boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) ? b(x[1]) : b(x[2])); }, booleans(3), booleans(3), 8);
    add_one("parity_of_four", {boolean_index, boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) != b(x[1]) != b(x[2]) != b(x[3])); }, booleans(4), booleans(4),
            7);
    // Lists.
    add_one("sum_of_list_squares", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long sum = 0;
                for (const integer& element : l(x[0])) sum += static_cast<long long>(element * element);
                return I(sum);
            },
            lists(1, 10), list_out, 9);
    add_one("twice_length_plus_one", {list_index}, integer_index,
            [](const inputs_t& x) { return I(2 * static_cast<long long>(l(x[0]).size()) + 1); }, lists(2, 8), list_out,
            6);
    add_one("sum_plus_length", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long sum = 0;
                for (const integer& element : l(x[0])) sum += static_cast<long long>(element);
                return I(sum + static_cast<long long>(l(x[0]).size()));
            },
            lists(3, 10), list_out, 7);
    add_one("product_of_list", {list_index}, integer_index,
            [](const inputs_t& x) {
                integer product = 1;
                for (const integer& element : l(x[0])) product *= element;
                return std::any(product);
            },
            lists(4, 10), list_out, 4);
    add_one("map_square", {list_index}, list_index,
            [](const inputs_t& x) {
                integer_list mapped;
                for (const integer& element : l(x[0])) mapped.push_back(element * element);
                return L(mapped);
            },
            lists(5, 8), list_out, 6);
    add_one("reverse_of_doubled", {list_index}, list_index,
            [](const inputs_t& x) {
                integer_list mapped;
                for (const integer& element : l(x[0])) mapped.insert(mapped.begin(), 2 * element);
                return L(mapped);
            },
            lists(6, 8), list_out, 8);
    // Text.
    add_one("shout_then_echo", {text_index}, text_index,
            [](const inputs_t& x) {
                std::string upper = t(x[0]);
                for (char& character : upper) character = static_cast<char>(std::toupper(character));
                return T(upper + t(x[0]));
            },
            texts(), text_out, 4);
    add_one("twice_text_length", {text_index}, integer_index,
            [](const inputs_t& x) { return I(2 * static_cast<long long>(t(x[0]).size())); }, texts(), text_out, 4);
    add_one("reverse_shout", {text_index}, text_index,
            [](const inputs_t& x) {
                std::string upper(t(x[0]).rbegin(), t(x[0]).rend());
                for (char& character : upper) character = static_cast<char>(std::toupper(character));
                return T(upper);
            },
            texts(), text_out, 3);
    // Composites: several regions, nested calls and folds with conditions.
    const auto wide = integers_1(-15, 20);
    const std::vector<inputs_t> wide_out{{I(-40)}, {I(-9)}, {I(2)}, {I(33)}};
    add_one("three_piece_polynomial", {integer_index}, integer_index,
            [](const inputs_t& x) {
                const long long v = i(x[0]);
                return I(v < 0 ? v * v + 1 : (v < 5 ? 3 * v - 2 : v * v * v - v));
            },
            wide, wide_out, 25);
    add_one("tax_brackets", {integer_index}, integer_index,
            [](const inputs_t& x) {
                const long long v = i(x[0]);
                return I(v < 10 ? 0 : (v < 30 ? 2 * v - 20 : 4 * v - 80));
            },
            integers_1(0, 45), {{I(100)}, {I(12)}, {I(-3)}}, 19);
    add_one("six_regions", {integer_index}, integer_index,
            [](const inputs_t& x) {
                const long long v = i(x[0]);
                if (v < -8) return I(2 * v + 5);
                if (v < -3) return I(v * v);
                if (v < 0) return I(-v);
                if (v < 4) return I(v * v * v);
                if (v < 10) return I(3 * v - 1);
                return I(50);
            },
            wide, wide_out, 41);
    add_one("clamp_product", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(std::clamp(i(x[0]) * i(x[1]), -6LL, 6LL)); }, integers_2(-4, 5),
            two_out, 17);
    add_one("bilinear_regions", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) {
                return I(i(x[0]) < i(x[1]) ? i(x[0]) * i(x[2]) + i(x[1]) : i(x[1]) * i(x[1]) - i(x[2]));
            },
            three, three_out, 14);
    add_one("cubic_in_three", {integer_index, integer_index, integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * i(x[1]) * i(x[2]) + i(x[0]) * i(x[0]) - 2 * i(x[1]) + 3); },
            three, three_out, 15);
    add_one("quadrants", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) {
                const long long u = i(x[0]);
                const long long v = i(x[1]);
                if (u < 0) return I(v < 0 ? u * v + 1 : v - u * u);
                if (v < 0) return I(u * u * v);
                return I(u < v ? u + 2 * v : u * v - v);
            },
            integers_2(-5, 5), two_out, 41);
    add_one("sum_of_positive_squares", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long sum = 0;
                for (const integer& element : l(x[0]))
                    if (element > 0) sum += static_cast<long long>(element * element);
                return I(sum);
            },
            lists(7, 40), list_out, 14);
    add_one("count_above_two", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long count = 0;
                for (const integer& element : l(x[0])) count += element > 2 ? 1 : 0;
                return I(count);
            },
            lists(8, 40), list_out, 12);
    add_one("sum_of_odd_images", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long sum = 0;
                for (const integer& element : l(x[0])) sum += 2 * static_cast<long long>(element) + 1;
                return I(sum);
            },
            lists(9, 12), list_out, 11);
    add_one("shout_reverse_echo", {text_index}, text_index,
            [](const inputs_t& x) {
                std::string upper(t(x[0]).rbegin(), t(x[0]).rend());
                for (char& character : upper) character = static_cast<char>(std::toupper(character));
                return T(upper + t(x[0]));
            },
            texts(), text_out, 5);
    // Algorithms: serial pipelines over lists. A function passed as a value counts its body plus one.
    const std::vector<inputs_t> pair_out{{L({3, -1, 4}), L({2, 7, -5})}, {L({9}), L({-9})}};
    add_one("sorted_descending", {list_index}, list_index,
            [](const inputs_t& x) {
                integer_list made = sorted(l(x[0]));
                std::reverse(made.begin(), made.end());
                return L(made);
            },
            lists(21, 12), list_out, 3);
    add_one("second_largest", {list_index}, integer_index,
            [](const inputs_t& x) {
                const integer_list made = sorted(l(x[0]));
                return made.size() < 2 ? I(0) : std::any(made[made.size() - 2]);
            },
            lists(22, 16), list_out, 5);
    add_one("spread", {list_index}, integer_index,
            [](const inputs_t& x) {
                const integer_list& list = l(x[0]);
                if (list.empty()) return I(0);
                return std::any(integer(*std::max_element(list.begin(), list.end()) -
                                        *std::min_element(list.begin(), list.end())));
            },
            lists(23, 16), list_out, 5);
    add_one("rotate_left", {list_index}, list_index,
            [](const inputs_t& x) {
                integer_list made = l(x[0]);
                if (!made.empty()) std::rotate(made.begin(), made.begin() + 1, made.end());
                return L(made);
            },
            lists(24, 12), list_out, 6);
    add_one("adjacent_differences", {list_index}, list_index, [](const inputs_t& x) { return L(differences(l(x[0]))); },
            lists(25, 12), list_out, 5);
    add_one("largest_step", {list_index}, integer_index,
            [](const inputs_t& x) {
                const integer_list steps = differences(l(x[0]));
                return steps.empty() ? I(0) : std::any(*std::max_element(steps.begin(), steps.end()));
            },
            lists(26, 16), list_out, 6);
    add_one("dot_product", {list_index, list_index}, integer_index,
            [](const inputs_t& x) {
                integer sum = 0;
                for (size_t index = 0; index < l(x[0]).size(); ++index) sum += l(x[0])[index] * l(x[1])[index];
                return std::any(sum);
            },
            list_pairs(27, 16), pair_out, 7);
    add_one("dot_with_reverse", {list_index}, integer_index,
            [](const inputs_t& x) {
                const integer_list& list = l(x[0]);
                integer sum = 0;
                for (size_t index = 0; index < list.size(); ++index) sum += list[index] * list[list.size() - 1 - index];
                return std::any(sum);
            },
            lists(28, 16), list_out, 8);
    add_one("count_positives", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long count = 0;
                for (const integer& element : l(x[0])) count += element > 0 ? 1 : 0;
                return I(count);
            },
            lists(29, 16), list_out, 7);
    add_one("pairwise_max", {list_index, list_index}, list_index,
            [](const inputs_t& x) {
                integer_list made;
                for (size_t index = 0; index < l(x[0]).size(); ++index)
                    made.push_back(std::max(l(x[0])[index], l(x[1])[index]));
                return L(made);
            },
            list_pairs(30, 12), pair_out, 10);
    add_one("sum_of_top_two", {list_index}, integer_index,
            [](const inputs_t& x) {
                const integer_list made = sorted(l(x[0]));
                integer sum = 0;
                for (size_t index = 0; index < 2 && index < made.size(); ++index) sum += made[made.size() - 1 - index];
                return std::any(sum);
            },
            lists(31, 16), list_out, 10);
    add_one("doubled_positives_summed", {list_index}, integer_index,
            [](const inputs_t& x) {
                integer sum = 0;
                for (const integer& element : l(x[0])) sum += element > 0 ? 2 * element : integer(0);
                return std::any(sum);
            },
            lists(32, 16), list_out, 14);
    add_one("squared_steps_summed", {list_index}, integer_index,
            [](const inputs_t& x) {
                integer sum = 0;
                for (const integer& step : differences(l(x[0]))) sum += step * step;
                return std::any(sum);
            },
            lists(33, 16), list_out, 13);
    add_one("sorted_merge", {list_index, list_index}, list_index,
            [](const inputs_t& x) {
                integer_list made = l(x[0]);
                made.insert(made.end(), l(x[1]).begin(), l(x[1]).end());
                return L(sorted(made));
            },
            list_pairs(34, 12), pair_out, 4);
    add_one("positives_descending", {list_index}, list_index,
            [](const inputs_t& x) {
                integer_list made;
                for (const integer& element : l(x[0]))
                    if (element > 0) made.push_back(element);
                made = sorted(made);
                std::reverse(made.begin(), made.end());
                return L(made);
            },
            lists(35, 12), list_out, 8);

    // Classic algorithms: loops over a pair of integers, found by the program search. Each is shown a small range and
    // held out on larger inputs, so only the algorithm itself, not a table, answers them.
    std::vector<inputs_t> gcd_shown;
    std::mt19937 gcd_generator(41);
    std::uniform_int_distribution<int> gcd_values(1, 60);
    for (size_t row = 0; row < 24; ++row)
        gcd_shown.push_back({I(gcd_values(gcd_generator)), I(gcd_values(gcd_generator))});
    add_one("euclid_gcd", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) {
                long long left = i(x[0]);
                long long right = i(x[1]);
                while (right != 0) {
                    const long long remainder = left % right;
                    left = right;
                    right = remainder;
                }
                return I(left);
            },
            gcd_shown, {{I(1071), I(462)}, {I(270), I(192)}, {I(97), I(89)}, {I(144), I(233)}, {I(1000), I(625)}},
            19);
    add_one("fibonacci", {integer_index}, integer_index,
            [](const inputs_t& x) {
                long long previous = 0;
                long long current = 1;
                for (long long step = 0; step < i(x[0]); ++step) {
                    const long long next = previous + current;
                    previous = current;
                    current = next;
                }
                return I(previous);
            },
            integers_1(0, 12), {{I(20)}, {I(30)}, {I(45)}}, 15);
    add_one("power", {integer_index, integer_index}, integer_index,
            [](const inputs_t& x) {
                long long result = 1;
                for (long long step = 0; step < i(x[1]); ++step) result *= i(x[0]);
                return I(result);
            },
            [] {
                std::vector<inputs_t> shown;
                for (long long base = -3; base <= 4; ++base)
                    for (long long exponent = 0; exponent <= 4; ++exponent) shown.push_back({I(base), I(exponent)});
                return shown;
            }(),
            {{I(2), I(20)}, {I(3), I(13)}, {I(-5), I(7)}, {I(10), I(9)}}, 15);
    // Recursion over a number's digits: shown the numbers up to 40, held out on much larger ones.
    const auto fold_digits = [](long long number, long long base, long long start, long long (*step)(long long,
                                                                                                      long long)) {
        std::vector<long long> digits;
        for (long long rest = number; rest > 0; rest /= base) digits.push_back(rest % base);
        long long folded = start;
        for (auto digit = digits.rbegin(); digit != digits.rend(); ++digit) folded = step(*digit, folded);
        return folded;
    };
    const std::vector<inputs_t> large_numbers{{I(1234)}, {I(98765)}, {I(65535)}, {I(1000000007)}};
    add_one("digit_sum", {integer_index}, integer_index,
            [fold_digits](const inputs_t& x) {
                return I(fold_digits(i(x[0]), 10, 0, [](long long digit, long long sum) { return digit + sum; }));
            },
            integers_1(0, 40), large_numbers, 4);
    add_one("popcount", {integer_index}, integer_index,
            [fold_digits](const inputs_t& x) {
                return I(fold_digits(i(x[0]), 2, 0, [](long long bit, long long count) { return bit + count; }));
            },
            integers_1(0, 40), large_numbers, 4);
    add_one("largest_digit", {integer_index}, integer_index,
            [fold_digits](const inputs_t& x) {
                return I(fold_digits(i(x[0]), 10, 0,
                                     [](long long digit, long long most) { return std::max(digit, most); }));
            },
            integers_1(0, 40), large_numbers, 4);
    // Folds that take another argument as their context, over random lists that are seldom each other's tails.
    const auto value_and_list = [](unsigned seed, size_t count) {
        std::mt19937 generator(seed);
        std::uniform_int_distribution<int> values(-3, 4);
        std::vector<inputs_t> made;
        for (const inputs_t& listed : lists(seed, count)) made.push_back({I(values(generator)), listed[0]});
        return made;
    };
    add_one("list_contains", {integer_index, list_index}, boolean_index,
            [](const inputs_t& x) {
                const integer_list& list = l(x[1]);
                return B(std::find(list.begin(), list.end(), integer(i(x[0]))) != list.end());
            },
            value_and_list(51, 24), value_and_list(52, 6), 11);
    add_one("horner", {integer_index, list_index}, integer_index,
            [](const inputs_t& x) {
                long long value = 0;
                const integer_list& coefficients = l(x[1]);
                for (auto coefficient = coefficients.rbegin(); coefficient != coefficients.rend(); ++coefficient)
                    value = static_cast<long long>(*coefficient) + i(x[0]) * value;
                return I(value);
            },
            value_and_list(53, 24), value_and_list(54, 6), 11);
    add_one("count_occurrences", {integer_index, list_index}, integer_index,
            [](const inputs_t& x) {
                const integer_list& list = l(x[1]);
                return I(static_cast<long long>(std::count(list.begin(), list.end(), integer(i(x[0])))));
            },
            value_and_list(55, 24), value_and_list(56, 6), 13);
    // A value and a tree that holds it about half the time, at any depth.
    const auto value_and_tree = [](unsigned seed, size_t count, int from, int to) {
        std::mt19937 generator(seed);
        std::uniform_int_distribution<int> values(-5, 9);
        std::vector<inputs_t> made;
        for (const inputs_t& tree : trees(seed, count, from, to)) {
            std::vector<long long> held;
            std::function<void(const integer_tree&)> collect = [&](const integer_tree& below) {
                if (below.node == nullptr) return;
                held.push_back(static_cast<long long>(below.node->value));
                collect(below.node->left);
                collect(below.node->right);
            };
            collect(tr(tree[0]));
            const bool held_one = !held.empty() && generator() % 2 == 0;
            made.push_back({I(held_one ? held[generator() % held.size()] : values(generator)), tree[0]});
        }
        return made;
    };
    add_one("tree_contains", {integer_index, tree_index}, boolean_index,
            [](const inputs_t& x) {
                std::function<bool(const integer_tree&)> contains = [&](const integer_tree& tree) {
                    return tree.node != nullptr && (static_cast<long long>(tree.node->value) == i(x[0]) ||
                                                    contains(tree.node->left) || contains(tree.node->right));
                };
                return B(contains(tr(x[1])));
            },
            value_and_tree(57, 32, 1, 6), value_and_tree(58, 6, 8, 12), 13);
    // Trees: structural recursion into integers, trees and lists. Shown trees are random, of up to six nodes, and
    // held-out ones of eight to twelve.
    const auto tree_shown = trees(31, 24, 1, 6);
    const auto tree_out = trees(32, 4, 8, 12);
    using fold_t = std::function<std::any(const integer_tree&)>;
    const auto add_tree = [&](std::string name, std::type_index out, std::function<std::any(const fold_t&,
                                                                                            const integer_tree&)> step,
                              size_t size) {
        add_one(name, {tree_index}, out,
                [step](const inputs_t& x) {
                    fold_t folded = [&](const integer_tree& tree) { return step(folded, tree); };
                    return folded(tr(x[0]));
                },
                tree_shown, tree_out, size);
    };
    add_tree("tree_size", integer_index, [](const fold_t& f, const integer_tree& tree) {
        return tree.node == nullptr ? I(0) : I(1 + i(f(tree.node->left)) + i(f(tree.node->right)));
    }, 9);
    add_tree("tree_sum", integer_index, [](const fold_t& f, const integer_tree& tree) {
        return tree.node == nullptr ? I(0)
                                    : I(static_cast<long long>(tree.node->value) + i(f(tree.node->left)) +
                                        i(f(tree.node->right)));
    }, 9);
    add_tree("tree_depth", integer_index, [](const fold_t& f, const integer_tree& tree) {
        return tree.node == nullptr ? I(0) : I(1 + std::max(i(f(tree.node->left)), i(f(tree.node->right))));
    }, 9);
    add_tree("tree_leaves", integer_index, [](const fold_t& f, const integer_tree& tree) {
        if (tree.node == nullptr) return I(0);
        const long long below = i(f(tree.node->left)) + i(f(tree.node->right));
        return I(below == 0 ? 1 : below);
    }, 14);
    add_tree("tree_mirror", tree_index, [](const fold_t& f, const integer_tree& tree) {
        return tree.node == nullptr ? Tr(tree) : Tr(node(tr(f(tree.node->right)), static_cast<long long>(
                                                              tree.node->value), tr(f(tree.node->left))));
    }, 8);
    add_tree("tree_doubled", tree_index, [](const fold_t& f, const integer_tree& tree) {
        return tree.node == nullptr ? Tr(tree) : Tr(node(tr(f(tree.node->left)), 2 * static_cast<long long>(
                                                              tree.node->value), tr(f(tree.node->right))));
    }, 10);
    add_tree("tree_inorder", list_index, [](const fold_t& f, const integer_tree& tree) {
        if (tree.node == nullptr) return L({});
        integer_list made_list = l(f(tree.node->left));
        made_list.push_back(tree.node->value);
        const std::any right = f(tree.node->right);
        for (const integer& element : l(right)) made_list.push_back(element);
        return L(made_list);
    }, 9);
    add_tree("tree_preorder", list_index, [](const fold_t& f, const integer_tree& tree) {
        if (tree.node == nullptr) return L({});
        integer_list made_list{tree.node->value};
        const std::any left = f(tree.node->left);
        const std::any right = f(tree.node->right);
        for (const integer& element : l(left)) made_list.push_back(element);
        for (const integer& element : l(right)) made_list.push_back(element);
        return L(made_list);
    }, 9);
    add_tree("tree_root_and_left", integer_index, [](const fold_t&, const integer_tree& tree) {
        if (tree.node == nullptr) return I(0);
        const integer_tree& left = tree.node->left;
        return I(static_cast<long long>(tree.node->value) +
                 (left.node == nullptr ? 0 : static_cast<long long>(left.node->value)));
    }, 6);
    // Counts: structural recursion over n, step(n, f(n − 1)) from f(0). Shown on 0 to 8, held out far beyond.
    const auto counts = integers_1(0, 8);
    const std::vector<inputs_t> count_out{{I(12)}, {I(15)}, {I(20)}};
    add_one("factorial", {integer_index}, integer_index,
            [](const inputs_t& x) {
                integer product = 1;
                for (long long factor = 2; factor <= i(x[0]); ++factor) product *= factor;
                return std::any(product);
            },
            counts, count_out, 4);
    add_one("triangular", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * (i(x[0]) + 1) / 2); }, counts, count_out, 4);
    add_one("sum_of_first_squares", {integer_index}, integer_index,
            [](const inputs_t& x) { return I(i(x[0]) * (i(x[0]) + 1) * (2 * i(x[0]) + 1) / 6); }, counts, count_out,
            9);
    add_one("power_of_two", {integer_index}, integer_index,
            [](const inputs_t& x) { return std::any(integer(1) << static_cast<unsigned>(i(x[0]))); }, counts,
            count_out, 7);
    add_one("countdown", {integer_index}, list_index,
            [](const inputs_t& x) {
                integer_list made_list;
                for (long long value = i(x[0]); value >= 1; --value) made_list.push_back(integer(value));
                return L(made_list);
            },
            counts, count_out, 4);
    add_one("count_is_even", {integer_index}, boolean_index, [](const inputs_t& x) { return B(i(x[0]) % 2 == 0); },
            counts, count_out, 6);
    // Lists by structural recursion, f(x : xs) from x and f(xs).
    add_one("all_positive", {list_index}, boolean_index,
            [](const inputs_t& x) {
                bool all = true;
                for (const integer& element : l(x[0])) all = all && element > 0;
                return B(all);
            },
            lists(41, 30), list_out, 9);
    add_one("any_above_five", {list_index}, boolean_index,
            [](const inputs_t& x) {
                bool any = false;
                for (const integer& element : l(x[0])) any = any || element > 5;
                return B(any);
            },
            lists(42, 30), list_out, 10);
    add_one("keep_odd", {list_index}, list_index,
            [](const inputs_t& x) {
                integer_list made_list;
                for (const integer& element : l(x[0]))
                    if (element % 2 != 0) made_list.push_back(element);
                return L(made_list);
            },
            lists(43, 30), list_out, 14);
    add_one("alternating_sum", {list_index}, integer_index,
            [](const inputs_t& x) {
                long long sum = 0;
                long long sign = 1;
                for (const integer& element : l(x[0])) {
                    sum += sign * static_cast<long long>(element);
                    sign = -sign;
                }
                return I(sum);
            },
            lists(44, 30), list_out, 7);
    // Booleans: circuits over more inputs.
    add_one("greater_of_two_bits", {boolean_index, boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(2 * b(x[0]) + b(x[1]) > 2 * b(x[2]) + b(x[3])); }, booleans(4),
            booleans(4), 11);
    add_one("equal_two_bits", {boolean_index, boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) == b(x[2]) && b(x[1]) == b(x[3])); }, booleans(4), booleans(4),
            9);
    add_one("exactly_one_of_three", {boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) + b(x[1]) + b(x[2]) == 1); }, booleans(3), booleans(3), 10);
    add_one("at_least_two_of_four", {boolean_index, boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(b(x[0]) + b(x[1]) + b(x[2]) + b(x[3]) >= 2); }, booleans(4),
            booleans(4), 15);
    add_one("parity_of_five",
            {boolean_index, boolean_index, boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B((b(x[0]) + b(x[1]) + b(x[2]) + b(x[3]) + b(x[4])) % 2 == 1); },
            booleans(5), booleans(5), 9);
    add_one("two_bit_adder_high", {boolean_index, boolean_index, boolean_index, boolean_index}, boolean_index,
            [](const inputs_t& x) { return B(((2 * b(x[0]) + b(x[1]) + 2 * b(x[2]) + b(x[3])) >> 1 & 1) == 1); },
            booleans(4), booleans(4), 7);
    return made;
}

// Longer classic algorithms, for the deep program search: factorial by a counted loop, and the binary length of a
// number by halving it until it is zero.
std::vector<problem> deep_problems() {
    std::vector<problem> made;
    made.push_back(problem{.name = "factorial",
                           .input_types = {integer_index},
                           .output_type = integer_index,
                           .target =
                               [](const inputs_t& x) {
                                   long long product = 1;
                                   for (long long factor = 2; factor <= i(x[0]); ++factor) product *= factor;
                                   return I(product);
                               },
                           .shown = integers_1(0, 7),
                           .held_out = {{I(10)}, {I(15)}, {I(20)}},
                           .reference_size = 17});
    made.push_back(problem{.name = "binary_length",
                           .input_types = {integer_index},
                           .output_type = integer_index,
                           .target =
                               [](const inputs_t& x) {
                                   long long length = 0;
                                   for (long long rest = i(x[0]); rest > 0; rest /= 2) ++length;
                                   return I(length);
                               },
                           .shown = integers_1(0, 40),
                           .held_out = {{I(1000)}, {I(65535)}, {I(1LL << 40)}},
                           .reference_size = 22});
    return made;
}

template<typename runtime_t>
void run_problem(const problem& solved, runtime_t& sut, const char* strategy) {
    std::vector<example> examples;
    for (const inputs_t& inputs : solved.shown)
        examples.push_back(example{.inputs = inputs, .output = solved.target(inputs)});
    const auto start = std::chrono::steady_clock::now();
    const bool found = sut.solve(examples, solved.input_types, solved.output_type);
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    ASSERT_TRUE(found);
    size_t right = 0;
    for (const inputs_t& inputs : solved.held_out) {
        const std::any expected = solved.target(inputs);
        const std::any got = sut.run(inputs);
        const bool same = solved.output_type == integer_index ? i(got) == i(expected)
                          : solved.output_type == boolean_index ? b(got) == b(expected)
                          : solved.output_type == list_index    ? l(got) == l(expected)
                          : solved.output_type == tree_index    ? same_tree(tr(got), tr(expected))
                                                                : t(got) == t(expected);
        right += same ? 1 : 0;
    }
    const bool generalizes = right == solved.held_out.size();
    std::cout << "BENCH " << strategy << " " << solved.name << " " << (generalizes ? "solved" : "UNSOLVED")
              << " nodes=" << sut.count_nodes() << " reference=" << solved.reference_size
              << " seconds=" << seconds << "\n";
    std::cout << sut.print();
    EXPECT_TRUE(generalizes);
    EXPECT_LE(sut.count_nodes(), solved.reference_size);
}

struct RichterBenchmark : public ::testing::TestWithParam<problem> {};
struct RichterDeepBenchmark : public ::testing::TestWithParam<problem> {};

}

TEST_P(RichterBenchmark, Eager) {
    richter_eager_runtime sut;
    run_problem(GetParam(), sut, "eager");
}

TEST_P(RichterBenchmark, Core) {
    richter_core_runtime sut;
    run_problem(GetParam(), sut, "core");
}

TEST_P(RichterBenchmark, Greedy) {
    richter_greedy_runtime sut;
    run_problem(GetParam(), sut, "greedy");
}

TEST_P(RichterDeepBenchmark, Core) {
    richter_core_runtime sut{11, 22};
    run_problem(GetParam(), sut, "deep");
}

INSTANTIATE_TEST_SUITE_P(Algorithms, RichterDeepBenchmark, ::testing::ValuesIn(deep_problems()),
                         [](const ::testing::TestParamInfo<problem>& info) { return info.param.name; });

INSTANTIATE_TEST_SUITE_P(Problems, RichterBenchmark, ::testing::ValuesIn(problems()),
                         [](const ::testing::TestParamInfo<problem>& info) { return info.param.name; });
