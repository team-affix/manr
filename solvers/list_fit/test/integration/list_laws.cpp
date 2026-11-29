#include <sstream>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "composition/list_fit_manifest.hpp"
#include "value_objects/poly_default_limits.hpp"
#include "value_objects/poly_fit_default_limits.hpp"

using ::testing::Contains;

namespace {

// The laws of list programs on real expressions: map and filter fusion, the identity map, reverses cancelling, and
// holes in a map's body bound by the polynomial hole binder.
struct ListLawsIntegrationTest : ::testing::Test {
    list_fit_manifest manifest{{}, k_poly_default_limits, k_poly_fit_default_limits, 20000};
    list_fit_rules_manifest& rules = manifest.rule_set_;
    const list_symbols& symbols = rules.list_symbols_;
    const expr* xs = parse("#0");
    std::vector<rewrite> out{};

    const expr* parse(const std::string& text) {
        return manifest.kernel_.parser_.parse(text);
    }
    const expr* make(uint32_t id, const std::vector<const expr*>& args) {
        return manifest.kernel_.exprs_.make_functor(id, args);
    }
    const expr* lam(const std::string& body) {
        return make(symbols.lambda, {parse(body)});
    }
    std::string print(const expr* e) {
        std::ostringstream os;
        manifest.kernel_.printer_.print(os, e);
        return os.str();
    }
    std::vector<std::string> detected(const expr* e) {
        out.clear();
        rules.local_rules_.detect(e, out);
        std::vector<std::string> texts;
        for (const rewrite& r : out)
            texts.push_back(print(r()));
        return texts;
    }
    std::string reduced(const expr* e) {
        search_record record{};
        list_fit_manifest::expander_t expander{rules.rules_, manifest.kernel_.cost_measurer_, record, record, record, record,
                                               record, e, 20000};
        while (record.steps() < 2000 && expander.expand()) {}
        return print(record.best());
    }
};

}

TEST_F(ListLawsIntegrationTest, AMapOverAMapIsFusedIntoOneBody) {
    const expr* e = make(symbols.map, {lam("#0 + 1"), make(symbols.map, {lam("2 * #0"), xs})});
    EXPECT_THAT(detected(e), Contains("map(lam(2 * #0 + 1), #0)"));
}

TEST_F(ListLawsIntegrationTest, FusionSubstitutesUnderTheBindersOfTheOuterBody) {
    // the outer body holds a fold whose step reads the element as #2: the inner body is shifted to meet it, and
    // the outer index #1 (the fold's list) stays
    const expr* step = make(symbols.lambda, {make(symbols.lambda, {parse("#0 + #2")})});
    const expr* outer = make(symbols.lambda, {make(symbols.fold, {step, parse("0"), parse("#1")})});
    const expr* e = make(symbols.map, {outer, make(symbols.map, {lam("#0 + 1"), parse("#1")})});
    EXPECT_THAT(detected(e), Contains("map(lam(fold(lam(lam(#0 + (#2 + 1))), 0, #1)), #1)"));
}

TEST_F(ListLawsIntegrationTest, ReversesCancelThroughMapsAndFilters) {
    const expr* e = make(symbols.reverse, {make(symbols.map, {lam("#0^2"), make(symbols.reverse, {xs})})});
    EXPECT_EQ(reduced(make(symbols.lambda, {e})), "lam(map(lam(#0^2), #0))");
}

TEST_F(ListLawsIntegrationTest, AFilterTwiceIsOneFilter) {
    const expr* positive = make(symbols.lambda, {make(rules.less_symbol_, {parse("0"), parse("#0")})});
    const expr* e = make(symbols.filter, {positive, make(symbols.filter, {positive, xs})});
    EXPECT_THAT(detected(e), Contains("filter(lam(lt(0, #0)), #0)"));
}

TEST_F(ListLawsIntegrationTest, AHoleInAFusedBodyIsBoundToMakeTheMapTheIdentity) {
    // reduce request #53: ?0 = 1
    const expr* e = make(symbols.map, {lam("#0 + ?0"), make(symbols.map, {lam("#0 - 1"), xs})});
    EXPECT_EQ(reduced(make(symbols.lambda, {e})), "lam(#0)");
}

TEST_F(ListLawsIntegrationTest, AFoldThatCopiesOrReversesIsAnAppend) {
    // reduce request #72: appending each head at the end reverses
    const expr* snoc = make(symbols.lambda, {make(symbols.lambda, {make(symbols.append, {parse("#1"),
        make(symbols.cons, {parse("#0"), make(symbols.nil, {})})})})});
    EXPECT_EQ(reduced(make(symbols.lambda, {make(symbols.fold, {snoc, make(symbols.nil, {}), xs})})),
              "lam(reverse(#0))");
}

TEST_F(ListLawsIntegrationTest, AHoleWhereAListGoesIsBoundToNil) {
    // reduce request #73: ?0 = nil
    const expr* copy = make(symbols.lambda, {make(symbols.lambda, {make(symbols.cons, {parse("#0"), parse("#1")})})});
    EXPECT_EQ(reduced(make(symbols.lambda, {make(symbols.fold, {copy, parse("?0"), xs})})), "lam(#0)");
}

TEST_F(ListLawsIntegrationTest, AFoldOverAMapIsOneFold) {
    // reduce request #74
    const expr* step = make(symbols.lambda, {make(symbols.lambda, {parse("#0 + #1")})});
    const expr* e = make(symbols.fold, {step, parse("0"), make(symbols.map, {lam("2 * #0"), xs})});
    EXPECT_THAT(detected(e), Contains("fold(lam(lam(2 * #0 + #1)), 0, #0)"));
}

TEST_F(ListLawsIntegrationTest, AFragmentAroundTwoArgumentsBecomesAHelper) {
    // reduce request #75: the sum of squares of the input and of its reverse, as one helper
    const expr* step = make(symbols.lambda, {make(symbols.lambda, {parse("#0 + #1")})});
    const expr* squares = make(symbols.fold, {step, parse("0"), make(symbols.map, {lam("#0^2"), xs})});
    const expr* reversed = make(symbols.fold, {step, parse("0"),
                                               make(symbols.map, {lam("#0^2"), make(symbols.reverse, {xs})})});
    const expr* e = make(symbols.cons, {squares, make(symbols.cons, {reversed, make(symbols.nil, {})})});
    out.clear();
    rules.helpers_.detect(e, out);
    ASSERT_EQ(out.size(), 1u);
    EXPECT_EQ(print(out[0]()),
              "let(lam(fold(lam(lam(#0 + #1)), 0, map(lam(#0^2), #0))), cons(app(#0, #1), cons(app(#0, reverse(#1)), nil)))");
}
