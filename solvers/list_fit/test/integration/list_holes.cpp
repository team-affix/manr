#include <sstream>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "composition/list_fit_manifest.hpp"
#include "list_fit_fixture.hpp"
#include "value_objects/poly_default_limits.hpp"
#include "value_objects/poly_fit_default_limits.hpp"

using ::testing::Contains;

namespace {

struct ListHolesIntegrationTest : ::testing::Test {
    list_fit_manifest manifest{{}, k_poly_default_limits, k_poly_fit_default_limits, 1};
    list_fit_rules_manifest& rules = manifest.rule_set_;
    std::vector<rewrite> out{};

    const expr* literal(int value) { return manifest.kernel_.literal_maker_.make_literal(value); }

    // squares of every list of up to 2 elements in [-2, 2], plus the given case, under an open catch-all
    const expr* squares_with(const expr* input, const expr* output) {
        std::vector<pw_data_point> points = rules.converter_.convert(sample_listed(all_lists(-2, 2, 2), squared));
        points.push_back(pw_data_point{.input = input, .output = output});
        return rules.piecewise_.builder_.build(points, 0);
    }
    std::vector<std::string> performed() {
        std::vector<std::string> texts;
        for (const rewrite& r : out) {
            std::ostringstream os;
            manifest.kernel_.printer_.print(os, r());
            texts.push_back(os.str());
        }
        return texts;
    }
    // the positives of every list of up to 3 elements in [-2, 2], plus the given case, under an open catch-all
    const expr* positives_with(const expr* input, const expr* output) {
        std::vector<pw_data_point> points = rules.converter_.convert(sample_listed(all_lists(-2, 2, 3), positives));
        points.push_back(pw_data_point{.input = input, .output = output});
        return rules.piecewise_.builder_.build(points, 0);
    }
    static std::vector<integer> positives(const std::vector<integer>& list) {
        std::vector<integer> kept;
        for (const integer& value : list)
            if (value > 0)
                kept.push_back(value);
        return kept;
    }
    static std::vector<integer> squared(const std::vector<integer>& list) {
        std::vector<integer> result;
        for (const integer& value : list)
            result.push_back(value * value);
        return result;
    }
};

}

TEST_F(ListHolesIntegrationTest, AnOutputListHoldingAHoleIsExplainedByTheModel) {
    const expr* input = rules.list_maker_.make_list({literal(3), literal(4), literal(1)});
    const expr* output = rules.list_maker_.make_list({literal(9), manifest.kernel_.exprs_.make_var(1), literal(1)});
    rules.piecewise_.binder_.detect(squares_with(input, output), out);
    EXPECT_THAT(performed(), Contains("lam(map(lam(#0^2), #0))"));
}

TEST_F(ListHolesIntegrationTest, AnOutputListHoldingAHoleTheModelCannotMatchStays) {
    const expr* input = rules.list_maker_.make_list({literal(3), literal(4), literal(1)});
    const expr* output = rules.list_maker_.make_list({literal(8), manifest.kernel_.exprs_.make_var(1), literal(1)});
    rules.piecewise_.binder_.detect(squares_with(input, output), out);
    EXPECT_THAT(performed(), Contains("pw(case(cons(3, cons(4, cons(1, nil))), cons(8, cons(?1, cons(1, nil)))), "
                                      "lam(map(lam(#0^2), #0)))"));
}

TEST_F(ListHolesIntegrationTest, AnInputListHoldingAHoleIsSolvedThroughTheModel) {
    // reduce request #20: squares, with ?2 in an input, so ?2^2 = 16
    const expr* input = rules.list_maker_.make_list({literal(3), manifest.kernel_.exprs_.make_var(2), literal(1)});
    const expr* output = rules.list_maker_.make_list({literal(9), literal(16), literal(1)});
    rules.piecewise_.binder_.detect(squares_with(input, output), out);
    EXPECT_THAT(performed(), Contains("lam(map(lam(#0^2), #0))"));
}

TEST_F(ListHolesIntegrationTest, AnInputListHoldingAHoleNoValueExplainsStays) {
    // ?2^2 = 15 has no integer root
    const expr* input = rules.list_maker_.make_list({literal(3), manifest.kernel_.exprs_.make_var(2), literal(1)});
    const expr* output = rules.list_maker_.make_list({literal(9), literal(15), literal(1)});
    rules.piecewise_.binder_.detect(squares_with(input, output), out);
    EXPECT_THAT(performed(), Contains("pw(case(cons(3, cons(?2, cons(1, nil))), cons(9, cons(15, cons(1, nil)))), "
                                      "lam(map(lam(#0^2), #0)))"));
}

TEST_F(ListHolesIntegrationTest, AnInputHoleTheFilterStopsAtIsBoundSoTheFilterReproducesTheCase) {
    // reduce request #36: `lt(0, ?1)` has no truth value until ?1 is bound; at ?1 = 0 the filter gives [4, 7]
    const expr* input = rules.list_maker_.make_list({literal(4), manifest.kernel_.exprs_.make_var(1), literal(-5),
                                                 literal(7)});
    const expr* start = positives_with(input, rules.list_maker_.make_list({literal(4), literal(7)}));
    search_record record{};
    list_fit_manifest::expander_t expander{rules.rules_, manifest.kernel_.cost_measurer_, record, record, record, record,
                                           record, start, 20000};
    while (record.steps() < 3000 && expander.expand()) {}
    std::ostringstream os;
    manifest.kernel_.printer_.print(os, record.best());
    EXPECT_EQ(os.str(), "lam(filter(lam(lt(0, #0)), #0))");
}
