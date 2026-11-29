#include <string>
#include <vector>
#include "composition/poly_rules_manifest.hpp"
#include "infrastructure/best_first_expander.hpp"
#include "infrastructure/search_record.hpp"
#include "poly_kernel_fixture.hpp"

using ::testing::Contains;
using ::testing::IsEmpty;
using ::testing::Not;

namespace {

// Expressions holding free variables `?n`: the hole binder alone, and a search over every rule.
struct PolyHolesIntegrationTest : PolyKernelFixture {
    poly_rules_manifest rules{kernel};
    std::vector<rewrite> out{};

    std::vector<std::string> bound(const std::string& text) {
        out.clear();
        rules.holes_.detect(parse(text), out);
        return print_all(perform(out));
    }
    std::string reduced(const std::string& text) {
        search_record record{};
        best_first_expander<poly_rules_manifest::rules_t, expr_cost_measurer, search_record, search_record, search_record, search_record, search_record> expander{
            rules.rules_, kernel.cost_measurer_, record, record, record, record, record, parse(text), 20000};
        while (record.steps() < 2000 && expander.expand()) {}
        return print(record.best());
    }
};

}

TEST_F(PolyHolesIntegrationTest, AHoleTwiceIsBoundToZero) {
    EXPECT_THAT(bound("?0 + ?0"), Contains("0"));
}

TEST_F(PolyHolesIntegrationTest, AHoleOfDegreeOneIsBoundToTheNearestQuotient) {
    // reduce request #17: (?0 + 1)^2 - ?0^2 is 2 * ?0 + 1, which ?0 = 0 leaves 1
    EXPECT_THAT(bound("(?0 + 1)^2 - ?0^2"), Contains("1"));
    // 3 * ?0 + 7: ?0 = -2 leaves 1
    EXPECT_THAT(bound("3 * ?0 + 7"), Contains("1"));
}

TEST_F(PolyHolesIntegrationTest, AHoleIsBoundToAnExpressionOfTheInputsThatCancelsTheRest) {
    // reduce request #26: ?0 = -y
    EXPECT_THAT(bound("x * ?0 + x * y"), Contains("0"));
    // ?0 = x + 1 cancels (x + 1) * (x - 1)
    EXPECT_THAT(bound("(x - 1) * ?0 - x^2 + 1"), Contains("0"));
}

TEST_F(PolyHolesIntegrationTest, AHoleOfDegreeOneIsAlsoBoundToLeaveOneVariableAlone) {
    // ?0 = -2 cancels everything, and ?0 = -1 leaves x: the body of an identity
    EXPECT_THAT(bound("?0 * x + 2 * x"), Contains("0"));
    EXPECT_THAT(bound("?0 * x + 2 * x"), Contains("x"));
    // ?0 = 1 leaves y
    EXPECT_THAT(bound("?0 + y - 1"), Contains("y"));
}

TEST_F(PolyHolesIntegrationTest, AHoleOfHigherDegreeIsBoundToARootOfTheRest) {
    // reduce request #25: ?0 = x
    EXPECT_THAT(bound("?0^2 - x^2 + 1"), Contains("1"));
    // ?0 = x + y
    EXPECT_THAT(bound("2 * ?0^3 - 2 * (x + y)^3 + 4"), Contains("4"));
}

TEST_F(PolyHolesIntegrationTest, OtherHolesStayHoles) {
    // ?1 = 0 drops ?0 * ?1, and ?0 stays
    EXPECT_THAT(bound("?0 * ?1 + ?0 * x + x"), Contains("?0 * x + x"));
}

TEST_F(PolyHolesIntegrationTest, NothingIsProposedWithoutAHole) {
    EXPECT_THAT(bound("(x + 1)^2 - x^2"), IsEmpty());
}

TEST_F(PolyHolesIntegrationTest, NothingIsProposedThatIsNotSmaller) {
    // ?0 alone is as small as anything it could become
    EXPECT_THAT(bound("?0"), IsEmpty());
}

TEST_F(PolyHolesIntegrationTest, SearchReducesExpressionsWithHolesToLiterals) {
    EXPECT_EQ(reduced("(?0 + 1)^2 - ?0^2"), "1");
    EXPECT_EQ(reduced("?0^2 - x^2 + 1"), "1");
    EXPECT_EQ(reduced("x * ?0 + x * y"), "0");
    EXPECT_EQ(reduced("?0 * ?1 - 5"), "-5");
}

TEST_F(PolyHolesIntegrationTest, AHoleIsBoundToTheShiftThatCompletesASquare) {
    // reduce request #32
    EXPECT_THAT(bound("(?0 - x)^2 + y"), Contains("y"));
    EXPECT_THAT(bound("2 * ?0^2 - 4 * x * ?0 + 2 * x^2 + z"), Contains("z"));
}

TEST_F(PolyHolesIntegrationTest, HolesLinearInTheExpressionAreBoundJointly) {
    // reduce request #33: every coefficient cancels, or every one but the constant
    EXPECT_THAT(bound("?0 * x^2 + ?1 * x + ?0 - (x + 1)^2"), Contains("0"));
    EXPECT_THAT(bound("?0 * x + ?1 * y - x + 2 * y + 5"), Contains("5"));
}

TEST_F(PolyHolesIntegrationTest, HolesInOneTermAreNotBoundJointly) {
    EXPECT_THAT(bound("?0 * ?1 * x - x + 3"), Not(Contains("3")));
}
