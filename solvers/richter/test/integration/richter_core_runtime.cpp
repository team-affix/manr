#include <any>
#include <cstddef>
#include <iostream>
#include <random>
#include <string>
#include <typeindex>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/richter_core_runtime.hpp"
#include "value_objects/example.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

// The core Richter solver end to end: from examples to the lookup piecewise, reduced by cut replacement and the case
// laws with the core candidates only.
struct RichterCoreRuntimeIntegrationTest : public ::testing::Test {
    richter_core_runtime sut;
    std::type_index integer_index = typeid(integer);
    std::type_index boolean_index = typeid(bool);
    std::type_index list_index = typeid(integer_list);
    std::type_index text_index = typeid(std::string);
    std::vector<example> examples;

    void add_example(std::vector<std::any> inputs, std::any output) {
        examples.push_back(example{.inputs = std::move(inputs), .output = std::move(output)});
    }
    void report() {
        std::cout << sut.print() << "nodes: " << sut.count_nodes() << "\n";
    }
};

}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsAnAffineFunction) {
    for (int x = -3; x <= 4; ++x)
        add_example({std::any(integer(x))}, std::any(integer(2 * x + 3)));
    ASSERT_TRUE(sut.solve(examples, {integer_index}, integer_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 5u);
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(integer(100))})), integer(203));
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsAPolynomial) {
    for (int x = -3; x <= 4; ++x)
        add_example({std::any(integer(x))}, std::any(integer(x * x + 1)));
    ASSERT_TRUE(sut.solve(examples, {integer_index}, integer_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 5u);
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(integer(10))})), integer(101));
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsTheMaximumOfTwoIntegers) {
    for (int a = -1; a <= 2; ++a)
        for (int b = -2; b <= 2; ++b)
            add_example({std::any(integer(a)), std::any(integer(b))}, std::any(integer(a > b ? a : b)));
    ASSERT_TRUE(sut.solve(examples, {integer_index, integer_index}, integer_index));
    report();
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(integer(7)), std::any(integer(-9))})), integer(7));
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsAnAbsoluteValue) {
    for (int x = -4; x <= 4; ++x)
        add_example({std::any(integer(x))}, std::any(integer(x < 0 ? -x : x)));
    ASSERT_TRUE(sut.solve(examples, {integer_index}, integer_index));
    report();
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(integer(-50))})), integer(50));
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsExclusiveOr) {
    for (int a = 0; a <= 1; ++a)
        for (int b = 0; b <= 1; ++b)
            add_example({std::any(a == 1), std::any(b == 1)}, std::any(a != b));
    ASSERT_TRUE(sut.solve(examples, {boolean_index, boolean_index}, boolean_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 3u);
}

TEST_F(RichterCoreRuntimeIntegrationTest, DecomposesMajorityThroughTheLookupsArms) {
    for (int a = 0; a <= 1; ++a)
        for (int b = 0; b <= 1; ++b)
            for (int c = 0; c <= 1; ++c)
                add_example({std::any(a == 1), std::any(b == 1), std::any(c == 1)}, std::any(a + b + c >= 2));
    ASSERT_TRUE(sut.solve(examples, {boolean_index, boolean_index, boolean_index}, boolean_index));
    report();
    for (const example& seen : examples)
        EXPECT_EQ(std::any_cast<bool>(sut.run(seen.inputs)), std::any_cast<bool>(seen.output));
}

TEST_F(RichterCoreRuntimeIntegrationTest, DecomposesAChoiceOfOperationThroughTheLookupsArms) {
    for (int op = 0; op <= 1; ++op)
        for (int a = -1; a <= 2; ++a)
            for (int b = -1; b <= 2; ++b)
                add_example({std::any(op == 1), std::any(integer(a)), std::any(integer(b))},
                            std::any(integer(op == 1 ? a + b : a * b)));
    ASSERT_TRUE(sut.solve(examples, {boolean_index, integer_index, integer_index}, integer_index));
    report();
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(true), std::any(integer(30)), std::any(integer(12))})),
              integer(42));
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(false), std::any(integer(6)), std::any(integer(7))})),
              integer(42));
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsTheSumOfAList) {
    add_example({std::any(integer_list{})}, std::any(integer(0)));
    add_example({std::any(integer_list{3})}, std::any(integer(3)));
    add_example({std::any(integer_list{1, 2})}, std::any(integer(3)));
    add_example({std::any(integer_list{4, -1, 5})}, std::any(integer(8)));
    add_example({std::any(integer_list{2, 2, 2, 7})}, std::any(integer(13)));
    ASSERT_TRUE(sut.solve(examples, {list_index}, integer_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 4u);
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsTheLengthOfAList) {
    add_example({std::any(integer_list{})}, std::any(integer(0)));
    add_example({std::any(integer_list{3})}, std::any(integer(1)));
    add_example({std::any(integer_list{1, 2})}, std::any(integer(2)));
    add_example({std::any(integer_list{4, -1, 5})}, std::any(integer(3)));
    ASSERT_TRUE(sut.solve(examples, {list_index}, integer_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 2u);
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsAMapOverAList) {
    add_example({std::any(integer_list{})}, std::any(integer_list{}));
    add_example({std::any(integer_list{3})}, std::any(integer_list{7}));
    add_example({std::any(integer_list{1, 2})}, std::any(integer_list{3, 5}));
    add_example({std::any(integer_list{4, -1, 5})}, std::any(integer_list{9, -1, 11}));
    ASSERT_TRUE(sut.solve(examples, {list_index}, list_index));
    report();
    EXPECT_EQ(std::any_cast<integer_list>(sut.run({std::any(integer_list{10, 20})})), (integer_list{21, 41}));
}

TEST_F(RichterCoreRuntimeIntegrationTest, KeepsTheLookupOnRandomData) {
    std::mt19937 generator(7);
    std::uniform_int_distribution<int> values(-1000, 1000);
    for (int x = 0; x < 8; ++x)
        add_example({std::any(integer(x))}, std::any(integer(values(generator))));
    ASSERT_TRUE(sut.solve(examples, {integer_index}, integer_index));
    report();
    for (const example& seen : examples)
        EXPECT_EQ(std::any_cast<integer>(sut.run(seen.inputs)), std::any_cast<integer>(seen.output));
}

TEST_F(RichterCoreRuntimeIntegrationTest, FindsAPalindromeMaker) {
    for (const std::string word : {"", "a", "ab", "abc", "race"})
        add_example({std::any(word)}, std::any(word + std::string(word.rbegin(), word.rend())));
    ASSERT_TRUE(sut.solve(examples, {text_index}, text_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 4u);
    EXPECT_EQ(std::any_cast<std::string>(sut.run({std::any(std::string("xy"))})), "xyyx");
}

TEST_F(RichterCoreRuntimeIntegrationTest, CrossesDomainsToMeasureAShout) {
    for (const std::string word : {"", "a", "hey", "hello"})
        add_example({std::any(word)}, std::any(integer(word.size() + 1)));
    ASSERT_TRUE(sut.solve(examples, {text_index}, integer_index));
    report();
    EXPECT_EQ(sut.count_nodes(), 4u);
    EXPECT_EQ(std::any_cast<integer>(sut.run({std::any(std::string("loud"))})), integer(5));
}
