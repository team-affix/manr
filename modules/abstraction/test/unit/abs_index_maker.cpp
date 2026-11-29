#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_index_maker.hpp"
#include "infrastructure/expr_pool.hpp"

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

struct MockSize {
    MOCK_METHOD(size_t, size, (), (const));
};

struct MockGetSymbol {
    MOCK_METHOD(uint32_t, get_symbol, (size_t), (const));
};

struct MockInsert {
    MOCK_METHOD(void, insert, (uint32_t));
};

using test_index_maker_t = abs_index_maker<MockInternSymbol, MockMakeFunctor, MockSize, MockGetSymbol, MockInsert>;

struct AbsIndexMakerTest : ::testing::Test {
    AbsIndexMakerTest() {
        ON_CALL(make_functor, make_functor(_, _))
            .WillByDefault(Invoke([this](uint32_t id, const std::vector<const expr*>& args) {
                return pool.make_functor(id, args);
            }));
    }

    expr_pool pool{};
    ::testing::NiceMock<MockInternSymbol> intern_symbol;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    ::testing::NiceMock<MockSize> size;
    ::testing::NiceMock<MockGetSymbol> get_symbol;
    ::testing::NiceMock<MockInsert> insert;
};

}

TEST_F(AbsIndexMakerTest, AHeldIndexIsMadeFromItsSymbolWithoutInterning) {
    ON_CALL(size, size()).WillByDefault(Return(4u));
    ON_CALL(get_symbol, get_symbol(2u)).WillByDefault(Return(42u));
    EXPECT_CALL(intern_symbol, intern_symbol(_)).Times(0);
    EXPECT_CALL(insert, insert(_)).Times(0);
    test_index_maker_t maker{intern_symbol, make_functor, size, get_symbol, insert, 0};
    EXPECT_EQ(maker.make_index(2), pool.make_functor(42, {}));
}

TEST_F(AbsIndexMakerTest, AnIndexPastTheHeldOnesInternsEverySymbolUpToIt) {
    test_index_maker_t maker{intern_symbol, make_functor, size, get_symbol, insert, 0};
    {
        InSequence order;
        EXPECT_CALL(size, size()).WillOnce(Return(1u)).WillOnce(Return(1u));
        EXPECT_CALL(intern_symbol, intern_symbol("#1")).WillOnce(Return(41u));
        EXPECT_CALL(insert, insert(41u));
        EXPECT_CALL(size, size()).WillOnce(Return(2u)).WillOnce(Return(2u));
        EXPECT_CALL(intern_symbol, intern_symbol("#2")).WillOnce(Return(42u));
        EXPECT_CALL(insert, insert(42u));
        EXPECT_CALL(size, size()).WillOnce(Return(3u));
        EXPECT_CALL(get_symbol, get_symbol(2u)).WillOnce(Return(42u));
    }
    EXPECT_EQ(maker.make_index(2), pool.make_functor(42, {}));
}

TEST_F(AbsIndexMakerTest, TheFirstIndicesAreMadeUpFront) {
    {
        InSequence order;
        EXPECT_CALL(size, size()).WillOnce(Return(0u)).WillOnce(Return(0u));
        EXPECT_CALL(intern_symbol, intern_symbol("#0")).WillOnce(Return(40u));
        EXPECT_CALL(insert, insert(40u));
        EXPECT_CALL(size, size()).WillOnce(Return(1u));
        EXPECT_CALL(get_symbol, get_symbol(0u)).WillOnce(Return(40u));
        EXPECT_CALL(size, size()).WillOnce(Return(1u)).WillOnce(Return(1u));
        EXPECT_CALL(intern_symbol, intern_symbol("#1")).WillOnce(Return(41u));
        EXPECT_CALL(insert, insert(41u));
        EXPECT_CALL(size, size()).WillOnce(Return(2u));
        EXPECT_CALL(get_symbol, get_symbol(1u)).WillOnce(Return(41u));
    }
    test_index_maker_t maker{intern_symbol, make_functor, size, get_symbol, insert, 2};
}
