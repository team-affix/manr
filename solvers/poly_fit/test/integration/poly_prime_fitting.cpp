#include <sstream>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "composition/poly_fit_manifest.hpp"
#include "infrastructure/num_primality_finder.hpp"
#include "infrastructure/num_prime_store.hpp"
#include "infrastructure/num_sieve_extender.hpp"
#include "value_objects/poly_default_limits.hpp"
#include "value_objects/poly_fit_default_limits.hpp"

using ::testing::Contains;

namespace {

// n -> 1 if n is prime, else 0, for n = 0..40
std::vector<poly_sample> primality_samples() {
    num_prime_store store{k_num_default_max_value};
    num_sieve_extender<num_prime_store> extender{store};
    num_primality_finder<num_prime_store, num_prime_store, num_sieve_extender<num_prime_store>, num_prime_store>
        primality_finder{store, store, extender, store};
    std::vector<poly_sample> samples;
    for (int n = 0; n <= 40; ++n)
        samples.push_back(poly_sample{.inputs = {n}, .output = primality_finder.find_primality(n).value() ? 1 : 0});
    return samples;
}

struct PolyPrimeFittingIntegrationTest : ::testing::Test {
    poly_fit_manifest manifest{1, primality_samples(), k_poly_default_limits, k_poly_fit_default_limits, 1};
    poly_fit_rules_manifest& rules = manifest.rule_set_;
    std::vector<rewrite> out{};

    std::vector<std::string> performed() {
        std::vector<std::string> texts;
        for (const rewrite& r : out) {
            std::ostringstream os;
            manifest.kernel_.printer_.print(os, r());
            texts.push_back(os.str());
        }
        return texts;
    }
};

}

TEST_F(PolyPrimeFittingIntegrationTest, PrimalityDataIsBoundToIsPrime) {
    rules.piecewise_.binder_.detect(rules.initial_, out);
    EXPECT_THAT(performed(), Contains("lam(is_prime(#0))"));
}

TEST_F(PolyPrimeFittingIntegrationTest, AFittedIsPrimeEvaluatesThroughTheApplyingEvaluator) {
    const expr* body = manifest.kernel_.exprs_.make_functor(rules.num_symbols_.is_prime,
                                                            {manifest.kernel_.parser_.parse("#0 + 1")});
    const expr* function = manifest.kernel_.exprs_.make_functor(rules.abs_symbols_.lambda, {body});
    const expr* at_six = manifest.kernel_.exprs_.make_functor(rules.point_symbol_,
                                                              {manifest.kernel_.literal_maker_.make_literal(6)});
    EXPECT_EQ(rules.pw_evaluator_.evaluate_at(function, at_six),
              std::optional<const expr*>(manifest.kernel_.literal_maker_.make_literal(1)));
}
