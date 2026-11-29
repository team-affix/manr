#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_substituter.hpp"
#include "infrastructure/expr_pool.hpp"

using ::testing::_;
using ::testing::Invoke;
using ::testing::Return;

namespace {

struct MockFindIndex {
    MOCK_METHOD(std::optional<size_t>, find_index, (const expr*), (const));
};

struct MockShiftIndices {
    MOCK_METHOD(const expr*, shift, (const expr*, int, size_t));
};

struct MockCountBound {
    MOCK_METHOD(size_t, count_bound, (const expr*, size_t), (const));
};

struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, const std::vector<const expr*>&));
};

constexpr uint32_t k_lambda = 1;
constexpr uint32_t k_add = 10;
constexpr uint32_t k_first_index = 50;

// an index `#k` is the nullary functor `k_first_index + k`; a `lam` binds one in its only argument
struct AbsSubstituterTest : ::testing::Test {
    AbsSubstituterTest() {
        ON_CALL(find_index, find_index(_)).WillByDefault(Invoke([](const expr* e) -> std::optional<size_t> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < k_first_index)
                return std::nullopt;
            return functor->id - k_first_index;
        }));
        ON_CALL(count_bound, count_bound(_, _)).WillByDefault(Invoke([](const expr* parent, size_t) -> size_t {
            return std::get<expr::functor>(parent->content).id == k_lambda ? 1 : 0;
        }));
        ON_CALL(make_functor, make_functor(_, _))
            .WillByDefault(Invoke([this](uint32_t id, const std::vector<const expr*>& args) {
                return pool.make_functor(id, args);
            }));
    }
    const expr* index(size_t value) { return pool.make_functor(static_cast<uint32_t>(k_first_index + value), {}); }
    const expr* add(const expr* left, const expr* right) { return pool.make_functor(k_add, {left, right}); }
    const expr* lam(const expr* body) { return pool.make_functor(k_lambda, {body}); }

    expr_pool pool{};
    ::testing::NiceMock<MockFindIndex> find_index;
    ::testing::NiceMock<MockShiftIndices> shift_indices;
    ::testing::NiceMock<MockCountBound> count_bound;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    abs_substituter<MockFindIndex, MockShiftIndices, MockCountBound, MockMakeFunctor> substituter{
        find_index, shift_indices, count_bound, make_functor};
    const expr* value = pool.make_functor(20, {});
    const expr* shifted = pool.make_functor(21, {});
};

}

TEST_F(AbsSubstituterTest, TheIndexIsReplacedByTheValue) {
    EXPECT_EQ(substituter.substitute(add(index(0), index(1)), 0, value), add(value, index(1)));
}

TEST_F(AbsSubstituterTest, NoOtherIndexMoves) {
    EXPECT_EQ(substituter.substitute(add(index(2), index(3)), 1, value), add(index(2), index(3)));
}

TEST_F(AbsSubstituterTest, UnderABinderTheIndexIsRaisedAndTheValueShifted) {
    EXPECT_CALL(shift_indices, shift(value, 1, 0)).WillOnce(Return(shifted));
    EXPECT_EQ(substituter.substitute(lam(add(index(0), index(1))), 0, value), lam(add(index(0), shifted)));
}

TEST_F(AbsSubstituterTest, ALeafThatIsNoIndexStays) {
    const expr* leaf = pool.make_functor(30, {});
    EXPECT_EQ(substituter.substitute(leaf, 0, value), leaf);
}
