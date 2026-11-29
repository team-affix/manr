#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_relation_matcher.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_spec.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};
struct MockFindElements {
    MOCK_METHOD(std::optional<std::vector<const expr*>>, find_elements, (const expr*));
};

struct ProgRelationMatcherTest : ::testing::Test {
    ProgRelationMatcherTest() {
        ON_CALL(find_literal_value, find_value(&zero)).WillByDefault(Return(integer(0)));
        ON_CALL(find_literal_value, find_value(&one)).WillByDefault(Return(integer(1)));
        ON_CALL(find_literal_value, find_value(&seven)).WillByDefault(Return(integer(7)));
        ON_CALL(find_elements, find_elements(_)).WillByDefault(Return(std::nullopt));
    }
    void list(const expr* value, std::vector<const expr*> elements) {
        ON_CALL(find_elements, find_elements(value)).WillByDefault(Return(elements));
    }

    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    ::testing::NiceMock<MockFindElements> find_elements;
    prog_relation_matcher<MockFindLiteralValue, MockFindElements> matcher{find_literal_value, find_elements};
    const expr zero{expr::functor{.id = 100, .args = {}}};
    const expr one{expr::functor{.id = 101, .args = {}}};
    const expr seven{expr::functor{.id = 107, .args = {}}};
    const expr got{expr::functor{.id = 1, .args = {}}};
    const expr wanted{expr::functor{.id = 2, .args = {}}};
};

}

TEST_F(ProgRelationMatcherTest, EqualMeansTheSameValue) {
    EXPECT_TRUE(matcher.match(k_prog_relation_equal, &got, &got));
    EXPECT_FALSE(matcher.match(k_prog_relation_equal, &got, &wanted));
}

TEST_F(ProgRelationMatcherTest, ATruthIsNonzeroExactlyWhereTheWantedIs) {
    EXPECT_TRUE(matcher.match(k_prog_relation_truth, &seven, &one));
    EXPECT_FALSE(matcher.match(k_prog_relation_truth, &zero, &one));
    EXPECT_FALSE(matcher.match(k_prog_relation_truth, &got, &one));
}

TEST_F(ProgRelationMatcherTest, APermutationHoldsTheSameElementsInAnyOrder) {
    list(&got, {&seven, &one, &seven});
    list(&wanted, {&one, &seven, &seven});
    EXPECT_TRUE(matcher.match(k_prog_relation_permutation, &got, &wanted));
    list(&got, {&seven, &one});
    EXPECT_FALSE(matcher.match(k_prog_relation_permutation, &got, &wanted));
}

TEST_F(ProgRelationMatcherTest, ASetIgnoresRepeats) {
    list(&got, {&seven, &one, &seven});
    list(&wanted, {&one, &seven});
    EXPECT_TRUE(matcher.match(k_prog_relation_set, &got, &wanted));
}

TEST_F(ProgRelationMatcherTest, ASupersequenceHoldsTheWantedInOrder) {
    list(&got, {&zero, &one, &seven});
    list(&wanted, {&one, &seven});
    EXPECT_TRUE(matcher.match(k_prog_relation_supersequence, &got, &wanted));
    list(&got, {&seven, &zero, &one});
    EXPECT_FALSE(matcher.match(k_prog_relation_supersequence, &got, &wanted));
}

TEST_F(ProgRelationMatcherTest, AValueThatIsNotAListMatchesNoListRelation) {
    list(&wanted, {&one});
    EXPECT_FALSE(matcher.match(k_prog_relation_permutation, &got, &wanted));
}
