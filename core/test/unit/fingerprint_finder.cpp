#include <cstddef>
#include <limits>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/fingerprint_finder.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using table_t = std::vector<bool>;
using order_t = std::vector<size_t>;

// Functions are hand-built definitions whose callable is a test lambda; each call is counted in `calls`, with the
// arguments and the steps it was handed kept in `seen_arguments` and `seen_steps`.
struct FingerprintFinderTest : public ::testing::Test {
    fingerprint_finder sut;

    size_t calls = 0;
    std::vector<std::vector<bool>> seen_arguments;
    std::vector<size_t> seen_steps;

    function_definition make_function(size_t parameter_count, function_definition::callable_t callable) {
        return function_definition{
            .name = "f", .parameter_count = parameter_count, .callable = std::move(callable), .expression = nullptr};
    }
    function_definition make_counted(size_t parameter_count, bool (*body)(const std::vector<bool>&)) {
        return make_function(parameter_count,
                             [this, body](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
                                 ++calls;
                                 EXPECT_TRUE(owner.evaluations.empty());
                                 seen_arguments.push_back(arguments);
                                 seen_steps.push_back(remaining_steps);
                                 return body(arguments);
                             });
    }
};

}

TEST_F(FingerprintFinderTest, TheDefaultMostInputsIsTen) {
    EXPECT_EQ(k_core_default_max_fingerprint_inputs, 10u);
}

TEST_F(FingerprintFinderTest, AFunctionOfNoInputsHasNoFingerprintAndIsNotCalled) {
    const function_definition constant = make_counted(0, [](const std::vector<bool>&) { return true; });
    EXPECT_FALSE(sut.find_fingerprint(constant).has_value());
    EXPECT_EQ(calls, 0u);
}

TEST_F(FingerprintFinderTest, AFunctionOfMoreInputsThanTheMostHasNoFingerprintAndIsNotCalled) {
    const fingerprint_finder small{2};
    const function_definition wide = make_counted(3, [](const std::vector<bool>& arguments) { return arguments[0]; });
    EXPECT_FALSE(small.find_fingerprint(wide).has_value());
    EXPECT_EQ(calls, 0u);
}

TEST_F(FingerprintFinderTest, AFunctionOfExactlyTheMostInputsHasAFingerprint) {
    const fingerprint_finder small{2};
    const function_definition both =
        make_counted(2, [](const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; });
    EXPECT_TRUE(small.find_fingerprint(both).has_value());
}

TEST_F(FingerprintFinderTest, TheFunctionIsCalledOnceOnEveryAssignmentWithUnlimitedStepsIntoScratch) {
    const function_definition both =
        make_counted(2, [](const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; });
    sut.find_fingerprint(both);
    EXPECT_EQ(calls, 4u);
    EXPECT_EQ(seen_arguments, (std::vector<std::vector<bool>>{{false, false}, {true, false}, {false, true}, {true, true}}));
    for (const size_t steps : seen_steps)
        EXPECT_EQ(steps, std::numeric_limits<size_t>::max());
}

TEST_F(FingerprintFinderTest, AFunctionThatIgnoresEveryInputHasNoFingerprint) {
    const function_definition constant = make_counted(2, [](const std::vector<bool>&) { return true; });
    EXPECT_FALSE(sut.find_fingerprint(constant).has_value());
}

TEST_F(FingerprintFinderTest, AFunctionThatFailsOnAnAssignmentHasNoFingerprint) {
    const function_definition failing = make_function(
        2, [](record&, size_t&, const std::vector<bool>& arguments) -> bool {
            if (arguments[0] && arguments[1])
                throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
            return arguments[0];
        });
    EXPECT_FALSE(sut.find_fingerprint(failing).has_value());
}

TEST_F(FingerprintFinderTest, TheIdentityIsFalseThenTrueOverItsOneInput) {
    const function_definition identity = make_counted(1, [](const std::vector<bool>& arguments) { return arguments[0]; });
    const std::optional<fingerprint> found = sut.find_fingerprint(identity);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value(), (fingerprint{.table = {false, true}, .order = {0}}));
}

TEST_F(FingerprintFinderTest, AnInputTheFunctionIgnoresIsDropped) {
    const function_definition second =
        make_counted(3, [](const std::vector<bool>& arguments) { return !arguments[1]; });
    const std::optional<fingerprint> found = sut.find_fingerprint(second);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value(), (fingerprint{.table = {true, false}, .order = {1}}));
}

TEST_F(FingerprintFinderTest, InputsAreSortedByHowOftenTheOutputIsTrueWhereTheyAreTrue) {
    // !a && b: true where b is true once, where a is true never; a comes first, and the first of the order is the
    // lowest bit of a place.
    const function_definition first_false =
        make_counted(2, [](const std::vector<bool>& arguments) { return !arguments[0] && arguments[1]; });
    const std::optional<fingerprint> found = sut.find_fingerprint(first_false);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value(), (fingerprint{.table = {false, false, true, false}, .order = {0, 1}}));
}

TEST_F(FingerprintFinderTest, TheSameFunctionWithItsInputsSwappedHasTheSameTableAndTheSwappedOrder) {
    const function_definition first_false =
        make_counted(2, [](const std::vector<bool>& arguments) { return !arguments[0] && arguments[1]; });
    const function_definition second_false =
        make_counted(2, [](const std::vector<bool>& arguments) { return arguments[0] && !arguments[1]; });
    const std::optional<fingerprint> first_found = sut.find_fingerprint(first_false);
    const std::optional<fingerprint> second_found = sut.find_fingerprint(second_false);
    ASSERT_TRUE(first_found.has_value());
    ASSERT_TRUE(second_found.has_value());
    EXPECT_EQ(first_found.value().table, second_found.value().table);
    EXPECT_EQ(first_found.value().order, (order_t{0, 1}));
    EXPECT_EQ(second_found.value().order, (order_t{1, 0}));
}

TEST_F(FingerprintFinderTest, InputsTiedOnTrueWhereTrueAreSortedByHowOftenFlippingThemFlipsTheOutput) {
    // True on exactly (x0, x1, x2) = (1, 0, 0), (0, 0, 1) and (0, 1, 1). x0 and x1 are each true where the output is
    // true once, but flipping x1 flips the output twice and flipping x0 six times, so x1 comes first; x2 is true where
    // the output is true twice, so it comes last.
    const function_definition tied = make_counted(3, [](const std::vector<bool>& arguments) {
        return (arguments[0] && !arguments[1] && !arguments[2]) || (!arguments[0] && arguments[2]);
    });
    const std::optional<fingerprint> found = sut.find_fingerprint(tied);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().order, (order_t{1, 0, 2}));
    EXPECT_EQ(found.value().table, (table_t{false, false, true, false, true, true, false, false}));
}

TEST_F(FingerprintFinderTest, InputsTiedOnBothCountsAreInInputOrder) {
    const function_definition both =
        make_counted(3, [](const std::vector<bool>& arguments) { return arguments[2] && arguments[0]; });
    const std::optional<fingerprint> found = sut.find_fingerprint(both);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value(), (fingerprint{.table = {false, false, false, true}, .order = {0, 2}}));
}
