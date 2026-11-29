#include <cstdint>
#include <optional>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/num_condition_atom_proposer.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Invoke;

namespace {

struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};
struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};
struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, const std::vector<const expr*>&));
};

constexpr uint32_t k_point = 40;
constexpr uint32_t k_element = 1;
constexpr uint32_t k_less = 50;
constexpr uint32_t k_equal = 51;
constexpr uint32_t k_modulo = 52;
constexpr uint32_t k_is_prime = 31;

// literals are nullary functors whose id is their value plus 100; the pool only builds inputs and expectations
struct NumConditionAtomProposerTest : ::testing::Test {
    NumConditionAtomProposerTest() {
        ON_CALL(find_literal_value, find_value(_)).WillByDefault(Invoke([](const expr* e) -> std::optional<integer> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 100)
                return std::nullopt;
            return integer(static_cast<int>(functor->id) - 100);
        }));
        ON_CALL(make_literal, make_literal(_)).WillByDefault(Invoke([this](const integer& value) {
            return literal(value.convert_to<int>());
        }));
        ON_CALL(make_functor, make_functor(_, _))
            .WillByDefault(Invoke([this](uint32_t id, const std::vector<const expr*>& args) {
                return pool.make_functor(id, args);
            }));
    }
    const expr* literal(int value) { return pool.make_functor(static_cast<uint32_t>(value + 100), {}); }
    pw_data_point point(int input) {
        return pw_data_point{.input = pool.make_functor(k_point, {literal(input)}), .output = literal(0)};
    }

    expr_pool pool{};
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    ::testing::NiceMock<MockMakeLiteral> make_literal;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    num_condition_atom_proposer<MockFindLiteralValue, MockMakeLiteral, MockMakeFunctor> proposer{
        find_literal_value, make_literal, make_functor, k_element, k_less, k_equal, k_modulo, k_is_prime, 2, 3};
    std::vector<const expr*> out;
    const expr* element = pool.make_functor(k_element, {});
};

}

TEST_F(NumConditionAtomProposerTest, PrimalityResiduesAndThresholdsAreProposed) {
    proposer.propose_atoms({point(4), point(7)}, out);
    const expr* by_two = pool.make_functor(k_modulo, {element, literal(2)});
    const expr* by_three = pool.make_functor(k_modulo, {element, literal(3)});
    EXPECT_EQ(out, (std::vector<const expr*>{
                       pool.make_functor(k_is_prime, {element}),
                       pool.make_functor(k_equal, {by_two, literal(0)}),
                       pool.make_functor(k_equal, {by_two, literal(1)}),
                       pool.make_functor(k_equal, {by_three, literal(0)}),
                       pool.make_functor(k_equal, {by_three, literal(1)}),
                       pool.make_functor(k_equal, {by_three, literal(2)}),
                       pool.make_functor(k_less, {literal(4), element}),
                       pool.make_functor(k_less, {element, literal(4)}),
                       pool.make_functor(k_less, {literal(7), element}),
                       pool.make_functor(k_less, {element, literal(7)}),
                   }));
}

TEST_F(NumConditionAtomProposerTest, TooManyDistinctValuesProposeNoThreshold) {
    proposer.propose_atoms({point(4), point(7), point(9)}, out);
    EXPECT_EQ(out.size(), 6u);
}

TEST_F(NumConditionAtomProposerTest, KeysOfTwoCoordinatesProposeNothing) {
    const pw_data_point pair{.input = pool.make_functor(k_point, {literal(1), literal(2)}), .output = literal(3)};
    proposer.propose_atoms({pair}, out);
    EXPECT_TRUE(out.empty());
}
