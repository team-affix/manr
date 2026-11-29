#include <algorithm>
#include <optional>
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

struct ListDetectorsIntegrationTest : ::testing::Test {
    list_fit_manifest manifest{{}, k_poly_default_limits, k_poly_fit_default_limits, 1};
    list_fit_rules_manifest& rules = manifest.rule_set_;
    std::vector<const expr*> out{};

    std::vector<pw_data_point> points(const std::vector<list_sample>& samples) {
        return rules.converter_.convert(samples);
    }
    std::string print(const expr* e) {
        std::ostringstream os;
        manifest.kernel_.printer_.print(os, e);
        return os.str();
    }
    std::vector<std::string> printed() {
        std::vector<std::string> texts;
        for (const expr* e : out) {
            std::ostringstream os;
            manifest.kernel_.printer_.print(os, e);
            texts.push_back(os.str());
        }
        return texts;
    }
};

std::vector<integer> doubled(const std::vector<integer>& list) {
    std::vector<integer> result;
    for (const integer& value : list)
        result.push_back(2 * value);
    return result;
}

}

TEST_F(ListDetectorsIntegrationTest, TheIntegerMapDetectorHandsElementPairsToTheElementDomain) {
    rules.integer_maps_.propose_hypotheses(points(sample_listed(all_lists(-2, 2, 2), doubled)), out);
    EXPECT_THAT(printed(), Contains("map(lam(2 * #0), #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheIntegerMapDetectorIgnoresOutputsOfAnotherLength) {
    rules.integer_maps_.propose_hypotheses(
        points({{.input = {1, 2}, .output = {5}, .output_is_list = true}, {.input = {3}, .output = {3, 3},
                                                                           .output_is_list = true}}),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheIntegerFoldDetectorReadsStepsOffListsAndTheirTails) {
    rules.integer_folds_.propose_hypotheses(points(sample_scalar(all_lists(0, 3, 2), [](const std::vector<integer>& list) {
                                        integer total = 0;
                                        for (const integer& value : list)
                                            total += value * value;
                                        return total;
                                    })),
                                    out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(#0^2 + #1)), 0, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheIntegerFoldDetectorNeedsTheEmptyList) {
    std::vector<list_sample> samples = sample_scalar(all_lists(0, 3, 2), [](const std::vector<integer>& list) {
        return integer(list.size());
    });
    samples.erase(samples.begin());
    rules.integer_folds_.propose_hypotheses(points(samples), out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheFilterDetectorKeepsValuesBelowAThreshold) {
    rules.filterings_.propose_hypotheses(points(sample_listed(all_lists(-2, 2, 2), [](const std::vector<integer>& list) {
                                             std::vector<integer> kept;
                                             for (const integer& value : list)
                                                 if (value < 1)
                                                     kept.push_back(value);
                                             return kept;
                                         })),
                                         out);
    EXPECT_THAT(printed(), Contains("filter(lam(lt(#0, 1)), #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheFilterDetectorCombinesThresholdsWhenNoOneThresholdSeparatesTheValues) {
    rules.filterings_.propose_hypotheses(points(sample_listed(all_lists(-7, 7, 2), [](const std::vector<integer>& list) {
                                             std::vector<integer> kept;
                                             for (const integer& value : list)
                                                 if (value != 0)
                                                     kept.push_back(value);
                                             return kept;
                                         })),
                                         out);
    ASSERT_FALSE(out.empty());
    const auto literal = [&](int value) { return manifest.kernel_.literal_maker_.make_literal(value); };
    const expr* input = rules.list_maker_.make_list({literal(-12), literal(0), literal(9), literal(0), literal(-1)});
    const expr* nonzero = rules.list_maker_.make_list({literal(-12), literal(9), literal(-1)});
    for (const expr* proposal : out)
        EXPECT_EQ(rules.evaluator_.evaluate_at(proposal, input), std::optional<const expr*>(nonzero)) << print(proposal);
}

TEST_F(ListDetectorsIntegrationTest, TheExtremumFoldDetectorReadsTheLargestElementWithTheEmptyListsOutputAsBase) {
    rules.extremum_folds_.propose_hypotheses(points(sample_scalar(all_lists(0, 3, 3), [](const std::vector<integer>& list) {
                                                 integer largest = 0;
                                                 for (const integer& value : list)
                                                     largest = std::max(largest, value);
                                                 return largest;
                                             })),
                                             out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(pw(when(lt(#1, #0), #0), #1))), 0, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheExtremumFoldDetectorReadsTheSmallestElementWithoutTails) {
    rules.extremum_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(20, 3, 8, -9, 9, 12), [](const std::vector<integer>& list) {
            return *std::min_element(list.begin(), list.end());
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(pw(when(lt(#0, #1), #0), #1))), 0, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheExtremumFoldDetectorTakesTheBaseFromOutputsBeyondEveryElement) {
    rules.extremum_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(20, 1, 4, 0, 5, 13), [](const std::vector<integer>& list) {
            return std::max(integer(2), *std::max_element(list.begin(), list.end()));
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(pw(when(lt(#1, #0), #0), #1))), 2, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheExtremumFoldDetectorProposesNothingForSums) {
    rules.extremum_folds_.propose_hypotheses(points(sample_scalar(all_lists(0, 3, 3), [](const std::vector<integer>& list) {
                                                 integer total = 0;
                                                 for (const integer& value : list)
                                                     total += value;
                                                 return total;
                                             })),
                                             out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheExtremumFoldDetectorDoesNotTakeAWrongLabelBeyondItsListAsTheBase) {
    std::vector<list_sample> samples = sample_scalar(random_lists(20, 3, 8, 1, 9, 16), [](const std::vector<integer>& list) {
        return *std::max_element(list.begin(), list.end());
    });
    samples[0].output[0] += 100;
    rules.extremum_folds_.propose_hypotheses(points(samples), out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(pw(when(lt(#1, #0), #0), #1))), 0, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheProductFoldDetectorReadsAProductWithoutTails) {
    rules.product_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(20, 2, 6, -5, 5, 21), [](const std::vector<integer>& list) {
            integer product = 1;
            for (const integer& value : list)
                product *= value;
            return product;
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(#0 * #1)), 1, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheProductFoldDetectorReadsALinearFactorAndABase) {
    rules.product_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(20, 1, 5, -4, 4, 22), [](const std::vector<integer>& list) {
            integer product = 3;
            for (const integer& value : list)
                product *= 2 - value;
            return product;
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(-1 * #0 * #1 + 2 * #1)), 3, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheProductFoldDetectorStartsPastAWrongLabelOnTheFirstList) {
    std::vector<list_sample> samples = sample_scalar(random_lists(20, 2, 6, 1, 5, 23), [](const std::vector<integer>& list) {
        integer product = 1;
        for (const integer& value : list)
            product *= value;
        return product;
    });
    samples[0].output[0] += 1;
    rules.product_folds_.propose_hypotheses(points(samples), out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(#0 * #1)), 1, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheProductFoldDetectorProposesNothingForSums) {
    rules.product_folds_.propose_hypotheses(points(sample_scalar(all_lists(0, 3, 3), [](const std::vector<integer>& list) {
                                                integer total = 0;
                                                for (const integer& value : list)
                                                    total += value;
                                                return total;
                                            })),
                                            out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheCountFoldDetectorCountsElementsAboveAThresholdWithoutTails) {
    rules.count_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(20, 3, 8, -9, 9, 24), [](const std::vector<integer>& list) {
            return integer(std::count_if(list.begin(), list.end(), [](const integer& value) { return value > 2; }));
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(pw(when(lt(2, #0), #1 + 1), #1))), 0, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheCountFoldDetectorCountsElementsBelowAThresholdFromABase) {
    rules.count_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(20, 3, 8, -9, 9, 25), [](const std::vector<integer>& list) {
            return 5 + integer(std::count_if(list.begin(), list.end(), [](const integer& value) { return value < -1; }));
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"fold(lam(lam(pw(when(lt(#0, -1), #1 + 1), #1))), 5, #0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheCountFoldDetectorProposesNothingForSums) {
    rules.count_folds_.propose_hypotheses(points(sample_scalar(random_lists(20, 3, 8, -9, 9, 26), [](const std::vector<integer>& list) {
                                              integer total = 0;
                                              for (const integer& value : list)
                                                  total += value;
                                              return total;
                                          })),
                                          out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheMapFilterDetectorReadsAMapOverAFilter) {
    rules.map_filters_.propose_hypotheses(
        points(sample_listed(random_lists(30, 2, 6, -9, 9, 28), [](const std::vector<integer>& list) {
            std::vector<integer> result;
            for (const integer& value : list)
                if (value > 0)
                    result.push_back(value * value);
            return result;
        })),
        out);
    EXPECT_THAT(printed(), Contains("map(lam(#0^2), filter(lam(lt(0, #0)), #0))"));
}

TEST_F(ListDetectorsIntegrationTest, TheMapFilterDetectorStartsLongListsFromTheListsEachValueAppearsIn) {
    // every long list mixes kept and removed values, so only the signature reading can start (reduce request #1)
    rules.map_filters_.propose_hypotheses(
        points(sample_listed(random_lists(30, 20, 40, -50, 50, 31), [](const std::vector<integer>& list) {
            std::vector<integer> result;
            for (const integer& value : list)
                if (value < 17)
                    result.push_back(2 * value + 1);
            return result;
        })),
        out);
    EXPECT_THAT(printed(), Contains("map(lam(2 * #0 + 1), filter(lam(lt(#0, 17)), #0))"));
}

TEST_F(ListDetectorsIntegrationTest, TheMapFilterDetectorHandsAFilterThatIsNoThresholdToTheConditionDomain) {
    rules.map_filters_.propose_hypotheses(
        points(sample_listed(random_lists(30, 20, 40, -50, 50, 31), [](const std::vector<integer>& list) {
            std::vector<integer> result;
            for (const integer& value : list)
                if (value % 2 == 0)
                    result.push_back(2 * value + 1);
            return result;
        })),
        out);
    EXPECT_THAT(printed(), Contains("map(lam(2 * #0 + 1), filter(lam(eq(mod(#0, 2), 0)), #0))"));
}

TEST_F(ListDetectorsIntegrationTest, TheMapFilterDetectorPairsNoValueWhoseListsAnotherValueShares) {
    // 1 and 2 always appear together, so neither 3 nor 5 can be paired by its lists alone, and no list keeps or
    // removes all of its values: nothing can start
    rules.map_filters_.propose_hypotheses(
        points({{.input = {1, 2, -4}, .output = {3, 5}, .output_is_list = true},
                {.input = {2, 1, -5}, .output = {5, 3}, .output_is_list = true}}),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheSumFoldDetectorReadsACountOfEvens) {
    rules.sum_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 8, -9, 9, 34), [](const std::vector<integer>& list) {
            integer count = 0;
            for (const integer& value : list)
                count += value % 2 == 0 ? 1 : 0;
            return count;
        })),
        out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(pw(when(eq(mod(#0, 2), 1), 0 + #1), 1 + #1))), 0, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheSumFoldDetectorLeavesAPlainSumToTheAffineDetector) {
    rules.sum_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 8, -9, 9, 34), [](const std::vector<integer>& list) {
            integer total = 0;
            for (const integer& value : list)
                total += value;
            return total;
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheReverseDetectorProposesThePrimitive) {
    rules.reversals_.propose_hypotheses(
        points(sample_listed(random_lists(30, 0, 6, -9, 9, 35), [](const std::vector<integer>& list) {
            return std::vector<integer>(list.rbegin(), list.rend());
        })),
        out);
    EXPECT_EQ(printed(), std::vector<std::string>{"reverse(#0)"});
}

TEST_F(ListDetectorsIntegrationTest, TheReverseDetectorLeavesTheIdentityAlone) {
    rules.reversals_.propose_hypotheses(
        points(sample_listed(random_lists(30, 0, 6, -9, 9, 35), [](const std::vector<integer>& list) { return list; })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheListedFoldDetectorReadsAReverse) {
    rules.listed_folds_.propose_hypotheses(
        points(sample_listed(random_lists(30, 0, 6, -9, 9, 35), [](const std::vector<integer>& list) {
            return std::vector<integer>(list.rbegin(), list.rend());
        })),
        out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(append(#1, cons(#0, nil)))), nil, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheListedFoldDetectorReadsADuplicationOfEachElement) {
    rules.listed_folds_.propose_hypotheses(
        points(sample_listed(random_lists(30, 0, 6, -9, 9, 51), [](const std::vector<integer>& list) {
            std::vector<integer> result;
            for (const integer& value : list) {
                result.push_back(value);
                result.push_back(value);
            }
            return result;
        })),
        out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(cons(#0, cons(#0, #1)))), nil, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheListedFoldDetectorRefutesDoublingStepsOnLongListsByLength) {
    // a step like append(#1, #1) would build 2^40 elements on these lists; the length check refutes it first
    rules.listed_folds_.propose_hypotheses(
        points(sample_listed(random_lists(30, 20, 40, -50, 50, 31), [](const std::vector<integer>& list) {
            return std::vector<integer>(list.rbegin(), list.rend());
        })),
        out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(append(#1, cons(#0, nil)))), nil, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheListedFoldDetectorProposesNothingForASort) {
    rules.listed_folds_.propose_hypotheses(
        points(sample_listed(random_lists(30, 2, 6, -9, 9, 54), [](const std::vector<integer>& list) {
            std::vector<integer> sorted = list;
            std::sort(sorted.begin(), sorted.end());
            return sorted;
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheMapFilterDetectorLeavesAPlainMapToTheMapDetector) {
    rules.map_filters_.propose_hypotheses(points(sample_listed(all_lists(-2, 2, 3), doubled)), out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheMapFilterDetectorLeavesAPlainFilterToTheFilterDetector) {
    rules.map_filters_.propose_hypotheses(
        points(sample_listed(all_lists(-2, 2, 3), [](const std::vector<integer>& list) {
            std::vector<integer> kept;
            for (const integer& value : list)
                if (value > 0)
                    kept.push_back(value);
            return kept;
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheSelectionFoldDetectorReadsTheLargestSquare) {
    rules.selection_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -9, 9, 32), [](const std::vector<integer>& list) {
            integer largest = 0;
            for (const integer& value : list)
                largest = std::max(largest, integer(value * value));
            return largest;
        })),
        out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(pw(when(lt(#1, #0^2), #0^2), #1))), 0, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheSelectionFoldDetectorReadsTheSmallestOfAnAffineFunction) {
    rules.selection_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -9, 9, 37), [](const std::vector<integer>& list) {
            integer smallest = 100;
            for (const integer& value : list)
                smallest = std::min(smallest, integer(2 * value + 1));
            return smallest;
        })),
        out);
    // without the empty list the data shows no base; any base at or above every output fits, and the highest is taken
    EXPECT_THAT(printed(), Contains("fold(lam(lam(pw(when(lt(2 * #0 + 1, #1), 2 * #0 + 1), #1))), 7, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheSelectionFoldDetectorLeavesTheLargestElementToTheExtremumDetector) {
    rules.selection_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -9, 9, 38), [](const std::vector<integer>& list) {
            return *std::max_element(list.begin(), list.end());
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheSelectionFoldDetectorProposesNothingForSums) {
    rules.selection_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -9, 9, 39), [](const std::vector<integer>& list) {
            integer total = 0;
            for (const integer& value : list)
                total += value;
            return total;
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheFactorFoldDetectorReadsAProductOfSquaresWithoutTails) {
    rules.factor_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -4, 4, 33), [](const std::vector<integer>& list) {
            integer product = 1;
            for (const integer& value : list)
                product *= value * value;
            return product;
        })),
        out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(#0^2 * #1)), 1, #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheFactorFoldDetectorLeavesAPlainProductToTheProductDetector) {
    rules.factor_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -4, 4, 40), [](const std::vector<integer>& list) {
            integer product = 1;
            for (const integer& value : list)
                product *= value;
            return product;
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheFactorFoldDetectorProposesNothingForSums) {
    rules.factor_folds_.propose_hypotheses(
        points(sample_scalar(random_lists(30, 2, 6, -4, 4, 41), [](const std::vector<integer>& list) {
            integer total = 0;
            for (const integer& value : list)
                total += value;
            return total;
        })),
        out);
    EXPECT_TRUE(out.empty());
}

TEST_F(ListDetectorsIntegrationTest, TheFilterDetectorHandsKeptAndRemovedValuesToTheConditionDomain) {
    rules.filterings_.propose_hypotheses(
        points({{.input = {4, 5, 6, 7}, .output = {5, 7}, .output_is_list = true},
                {.input = {9, 2, 11}, .output = {2, 11}, .output_is_list = true},
                {.input = {3, 8, 13, 10}, .output = {3, 13}, .output_is_list = true}}),
        out);
    EXPECT_THAT(printed(), Contains("filter(lam(is_prime(#0)), #0)"));
}

TEST_F(ListDetectorsIntegrationTest, TheFilterDetectorReadsAConditionOfThreePredicates) {
    // keep the values where exactly one or all three of: a multiple of 3, above 25, prime
    const auto condition = [](const integer& value) {
        bool prime = value >= 2;
        for (integer divisor = 2; divisor * divisor <= value; ++divisor)
            prime = prime && value % divisor != 0;
        return ((value % 3 == 0) != (value > 25)) != prime;
    };
    std::vector<list_sample> samples;
    for (int start = 0; start < 60; start += 4) {
        std::vector<integer> list{start, start + 1, start + 2, start + 3};
        std::vector<integer> kept;
        for (const integer& value : list)
            if (condition(value))
                kept.push_back(value);
        samples.push_back(list_sample{.input = list, .output = kept, .output_is_list = true});
    }
    rules.filterings_.propose_hypotheses(points(samples), out);
    // the smallest proposal keeps exactly the right values of a list beyond the data
    ASSERT_FALSE(out.empty());
    const std::vector<integer> fresh{61, 66, 3, 27, 97, 10, 9, 89, 90};
    std::vector<const expr*> input;
    std::vector<const expr*> expected;
    for (const integer& value : fresh) {
        input.push_back(manifest.kernel_.literal_maker_.make_literal(value));
        if (condition(value))
            expected.push_back(manifest.kernel_.literal_maker_.make_literal(value));
    }
    const expr* smallest = out.front();
    for (const expr* proposal : out)
        smallest = manifest.kernel_.cost_measurer_.measure_cost(proposal) < manifest.kernel_.cost_measurer_.measure_cost(smallest) ? proposal : smallest;
    EXPECT_EQ(rules.evaluator_.evaluate_at(smallest, rules.list_maker_.make_list(input)),
              std::optional<const expr*>(rules.list_maker_.make_list(expected)))
        << print(smallest);
}

TEST_F(ListDetectorsIntegrationTest, TheSumFoldDetectorReadsASumOverAPrimalityCondition) {
    std::vector<list_sample> samples;
    for (const std::vector<integer>& list : random_lists(40, 3, 10, 0, 20, 80)) {
        integer total = 0;
        for (const integer& value : list) {
            bool prime = value >= 2;
            for (integer divisor = 2; divisor * divisor <= value; ++divisor)
                prime = prime && value % divisor != 0;
            total += prime ? value : integer(0);
        }
        samples.push_back(list_sample{.input = list, .output = {total}, .output_is_list = false});
    }
    rules.sum_folds_.propose_hypotheses(points(samples), out);
    EXPECT_THAT(printed(), Contains("fold(lam(lam(pw(when(is_prime(#0), #0 + #1), 0 + #1))), 0, #0)"));
}
