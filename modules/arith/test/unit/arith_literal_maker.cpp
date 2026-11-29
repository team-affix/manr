#include <cstdint>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/arith_literal_maker.hpp"
#include "infrastructure/expr_pool.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Invoke;
using ::testing::Return;

namespace {

struct MockInternSymbol {
    MOCK_METHOD(uint32_t, intern_symbol, (const std::string&));
};

struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, const std::vector<const expr*>&));
};

struct MockInsert {
    MOCK_METHOD(void, insert, (uint32_t, const integer&));
};

struct ArithLiteralMakerTest : ::testing::Test {
    ArithLiteralMakerTest() {
        ON_CALL(make_functor, make_functor(_, _))
            .WillByDefault(Invoke([this](uint32_t id, const std::vector<const expr*>& args) {
                return pool.make_functor(id, args);
            }));
    }

    expr_pool pool{};
    ::testing::NiceMock<MockInternSymbol> intern_symbol;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    ::testing::NiceMock<MockInsert> insert;
    arith_literal_maker<MockInternSymbol, MockMakeFunctor, MockInsert> maker{intern_symbol, make_functor, insert};
};

}

TEST_F(ArithLiteralMakerTest, ALiteralIsTheNullaryFunctorOfItsDecimalText) {
    ON_CALL(intern_symbol, intern_symbol("-3")).WillByDefault(Return(42u));
    EXPECT_EQ(maker.make_literal(integer(-3)), pool.make_functor(42, {}));
}

TEST_F(ArithLiteralMakerTest, TheSymbolIsInternedThenInsertedWithItsValueThenMade) {
    const integer value("18446744073709551614");
    InSequence order;
    EXPECT_CALL(intern_symbol, intern_symbol("18446744073709551614")).WillOnce(Return(42u));
    EXPECT_CALL(insert, insert(42u, value));
    EXPECT_CALL(make_functor, make_functor(42u, std::vector<const expr*>{}));
    maker.make_literal(value);
}
