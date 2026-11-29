#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_index_shifter.hpp"
#include "infrastructure/expr_pool.hpp"

using ::testing::_;
using ::testing::Invoke;
using ::testing::Return;

namespace {

struct MockFindIndex {
    MOCK_METHOD(std::optional<size_t>, find_index, (const expr*), (const));
};

struct MockMakeIndex {
    MOCK_METHOD(const expr*, make_index, (size_t));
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
struct AbsIndexShifterTest : ::testing::Test {
    AbsIndexShifterTest() {
        ON_CALL(find_index, find_index(_)).WillByDefault(Invoke([](const expr* e) -> std::optional<size_t> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < k_first_index)
                return std::nullopt;
            return functor->id - k_first_index;
        }));
        ON_CALL(make_index, make_index(_)).WillByDefault(Invoke([this](size_t value) { return index(value); }));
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
    ::testing::NiceMock<MockMakeIndex> make_index;
    ::testing::NiceMock<MockCountBound> count_bound;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    abs_index_shifter<MockFindIndex, MockMakeIndex, MockCountBound, MockMakeFunctor> shifter{
        find_index, make_index, count_bound, make_functor};
};

}

TEST_F(AbsIndexShifterTest, AnIndexAtOrPastTheCutoffMoves) {
    EXPECT_EQ(shifter.shift(add(index(1), index(2)), 2, 1), add(index(3), index(4)));
}

TEST_F(AbsIndexShifterTest, AnIndexBelowTheCutoffStays) {
    EXPECT_EQ(shifter.shift(add(index(0), index(1)), 1, 1), add(index(0), index(2)));
}

TEST_F(AbsIndexShifterTest, AnIndexCanMoveOutward) {
    EXPECT_EQ(shifter.shift(index(3), -1, 0), index(2));
}

TEST_F(AbsIndexShifterTest, ABinderRaisesTheCutoffInsideIt) {
    EXPECT_EQ(shifter.shift(lam(add(index(0), index(1))), 1, 0), lam(add(index(0), index(2))));
}

TEST_F(AbsIndexShifterTest, ALeafThatIsNoIndexStays) {
    const expr* leaf = pool.make_functor(20, {});
    EXPECT_EQ(shifter.shift(leaf, 1, 0), leaf);
    EXPECT_EQ(shifter.shift(pool.make_var(3), 1, 0), pool.make_var(3));
}
