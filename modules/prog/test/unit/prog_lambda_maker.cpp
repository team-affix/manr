#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_lambda_maker.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_symbols.hpp"

using ::testing::ElementsAre;
using ::testing::Return;

namespace {

struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};
struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, (const std::vector<const expr*>&)));
};

constexpr uint32_t k_lambda = 36;
constexpr uint32_t k_lambdas = 37;

struct ProgLambdaMakerTest : ::testing::Test {
    prog_symbols symbols{.add = 1, .sub = 2, .mul = 3, .pow = 4, .mod = 5, .max = 6, .min = 7, .less = 8,
                         .less_equal = 9, .equal = 10, .conjunction = 11, .disjunction = 12, .negation = 13,
                         .piecewise = 14, .region = 15, .nil = 16, .cons = 17, .head = 18, .tail = 19, .length = 20,
                         .reverse = 21, .append = 22, .sort = 23, .unique = 24, .member = 25, .map = 26,
                         .filter = 27, .fold = 28, .scan = 29, .zip_with = 30, .leaf = 31, .node = 32,
                         .tree_fold = 33, .field = 34, .reachable = 35, .lambda = k_lambda, .lambdas = k_lambdas,
                         .application = 38, .binding = 39, .point = 40};
    ::testing::NiceMock<MockMakeLiteral> make_literal;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    prog_lambda_maker<MockMakeLiteral, MockMakeFunctor> maker{make_literal, make_functor, symbols};
    const expr body{expr::functor{.id = 50, .args = {}}};
    const expr three{expr::functor{.id = 103, .args = {}}};
    const expr inner{expr::functor{.id = k_lambda, .args = {&body}}};
    const expr outer{expr::functor{.id = k_lambda, .args = {&inner}}};
    const expr many{expr::functor{.id = k_lambdas, .args = {&three, &body}}};
};

}

TEST_F(ProgLambdaMakerTest, OneParameterIsALam) {
    EXPECT_CALL(make_functor, make_functor(k_lambda, ElementsAre(&body))).WillOnce(Return(&inner));
    EXPECT_EQ(maker.make_lambda(1, &body), &inner);
}

TEST_F(ProgLambdaMakerTest, TwoParametersAreTwoNestedLams) {
    EXPECT_CALL(make_functor, make_functor(k_lambda, ElementsAre(&body))).WillOnce(Return(&inner));
    EXPECT_CALL(make_functor, make_functor(k_lambda, ElementsAre(&inner))).WillOnce(Return(&outer));
    EXPECT_EQ(maker.make_lambda(2, &body), &outer);
}

TEST_F(ProgLambdaMakerTest, ThreeParametersAreOneLamsCountingThem) {
    EXPECT_CALL(make_literal, make_literal(integer(3))).WillOnce(Return(&three));
    EXPECT_CALL(make_functor, make_functor(k_lambdas, ElementsAre(&three, &body))).WillOnce(Return(&many));
    EXPECT_EQ(maker.make_lambda(3, &body), &many);
}

TEST_F(ProgLambdaMakerTest, NoParametersIsTheBodyItself) {
    EXPECT_CALL(make_functor, make_functor).Times(0);
    EXPECT_EQ(maker.make_lambda(0, &body), &body);
}
