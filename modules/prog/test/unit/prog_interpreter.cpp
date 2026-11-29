#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/prog_interpreter.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_symbols.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockFindIndex {
    MOCK_METHOD(std::optional<size_t>, find_index, (const expr*));
};
struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};
struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};
struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, (const std::vector<const expr*>&)));
};
struct MockFindElements {
    MOCK_METHOD(std::optional<std::vector<const expr*>>, find_elements, (const expr*));
};
struct MockMakeList {
    MOCK_METHOD(const expr*, make_list, ((const std::vector<const expr*>&)));
};
struct MockFindHole {
    MOCK_METHOD(const expr::var*, find_hole, (const expr*));
};

constexpr uint32_t k_add = 1;
constexpr uint32_t k_sub = 2;
constexpr uint32_t k_mul = 3;
constexpr uint32_t k_equal = 10;
constexpr uint32_t k_nil = 16;
constexpr uint32_t k_cons = 17;
constexpr uint32_t k_head = 18;
constexpr uint32_t k_map = 26;
constexpr uint32_t k_field = 34;
constexpr uint32_t k_reachable = 35;
constexpr uint32_t k_lambda = 36;
constexpr uint32_t k_lambdas = 37;
constexpr uint32_t k_application = 38;
constexpr uint32_t k_binding = 39;
constexpr uint32_t k_edge = 70;

using test_interpreter_t = prog_interpreter<MockFindIndex, MockFindLiteralValue, MockMakeLiteral, MockMakeFunctor,
                                            MockFindElements, MockMakeList, MockFindHole>;

// indices `#k` are nullary functors of id 50 + k; literals are nullary functors whose id is their value plus 100;
// lists are `cons` chains ending in `nil`
struct ProgInterpreterTest : ::testing::Test {
    ProgInterpreterTest() {
        ON_CALL(find_index, find_index(_)).WillByDefault([](const expr* e) -> std::optional<size_t> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 50 || functor->id >= 60)
                return std::nullopt;
            return functor->id - 50;
        });
        ON_CALL(find_literal_value, find_value(_)).WillByDefault([](const expr* e) -> std::optional<integer> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 100)
                return std::nullopt;
            return integer(static_cast<int>(functor->id) - 100);
        });
        ON_CALL(make_literal, make_literal(_)).WillByDefault([this](const integer& value) {
            return pool.make_functor(static_cast<uint32_t>(value.convert_to<int>() + 100), {});
        });
        ON_CALL(make_functor, make_functor(_, _)).WillByDefault(
            [this](uint32_t id, const std::vector<const expr*>& args) { return pool.make_functor(id, args); });
        ON_CALL(find_elements, find_elements(_)).WillByDefault(Return(std::nullopt));
        ON_CALL(make_list, make_list(_)).WillByDefault([this](const std::vector<const expr*>& elements) {
            const expr* list = pool.make_functor(k_nil, {});
            for (auto element = elements.rbegin(); element != elements.rend(); ++element)
                list = pool.make_functor(k_cons, {*element, list});
            return list;
        });
        ON_CALL(find_hole, find_hole(_)).WillByDefault(Return(nullptr));
    }
    const expr* literal(int value) { return pool.make_functor(static_cast<uint32_t>(value + 100), {}); }
    const expr* index(uint32_t position) { return pool.make_functor(50 + position, {}); }
    const expr* make(uint32_t id, const std::vector<const expr*>& args) { return pool.make_functor(id, args); }
    const expr* list(const std::vector<const expr*>& elements) {
        const expr* made = make_list.make_list(elements);
        ON_CALL(find_elements, find_elements(made)).WillByDefault(Return(elements));
        return made;
    }

    expr_pool pool{};
    prog_symbols symbols{.add = k_add, .sub = k_sub, .mul = k_mul, .pow = 4, .mod = 5, .max = 6, .min = 7,
                         .less = 8, .less_equal = 9, .equal = k_equal, .conjunction = 11, .disjunction = 12,
                         .negation = 13, .piecewise = 14, .region = 15, .nil = k_nil, .cons = k_cons,
                         .head = k_head, .tail = 19, .length = 20, .reverse = 21, .append = 22, .sort = 23,
                         .unique = 24, .member = 25, .map = k_map, .filter = 27, .fold = 28, .scan = 29,
                         .zip_with = 30, .leaf = 31, .node = 32, .tree_fold = 33, .field = k_field,
                         .reachable = k_reachable, .lambda = k_lambda, .lambdas = k_lambdas,
                         .application = k_application, .binding = k_binding, .point = 40};
    ::testing::NiceMock<MockFindIndex> find_index;
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    ::testing::NiceMock<MockMakeLiteral> make_literal;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    ::testing::NiceMock<MockFindElements> find_elements;
    ::testing::NiceMock<MockMakeList> make_list;
    ::testing::NiceMock<MockFindHole> find_hole;
    test_interpreter_t interpreter{find_index, find_literal_value, make_literal, make_functor, find_elements,
                                   make_list, find_hole, symbols};
};

}

TEST_F(ProgInterpreterTest, AnIndexReadsTheEnvironmentWithTheInnermostLast) {
    EXPECT_EQ(interpreter.interpret(index(1), {literal(7), literal(8)}, {}), std::optional<const expr*>(literal(7)));
    EXPECT_EQ(interpreter.interpret(index(0), {literal(7), literal(8)}, {}), std::optional<const expr*>(literal(8)));
}

TEST_F(ProgInterpreterTest, AnUnboundIndexHasNoValue) {
    EXPECT_FALSE(interpreter.interpret(index(2), {literal(7)}, {}).has_value());
}

TEST_F(ProgInterpreterTest, ArithmeticOnLiteralsIsALiteral) {
    EXPECT_EQ(interpreter.interpret(make(k_sub, {make(k_add, {literal(2), literal(3)}), literal(1)}), {}, {}),
              std::optional<const expr*>(literal(4)));
}

TEST_F(ProgInterpreterTest, ArithmeticOnAHoleStaysSymbolic) {
    const expr* hole = pool.make_var(1);
    ON_CALL(find_hole, find_hole(hole)).WillByDefault(Return(&std::get<expr::var>(hole->content)));
    EXPECT_EQ(interpreter.interpret(make(k_add, {index(0), literal(1)}), {hole}, {}),
              std::optional<const expr*>(make(k_add, {hole, literal(1)})));
}

TEST_F(ProgInterpreterTest, AComparisonOnAHoleHasNoValue) {
    const expr* hole = pool.make_var(1);
    ON_CALL(find_hole, find_hole(hole)).WillByDefault(Return(&std::get<expr::var>(hole->content)));
    EXPECT_FALSE(interpreter.interpret(make(k_equal, {index(0), literal(1)}), {hole}, {}).has_value());
}

TEST_F(ProgInterpreterTest, AFunctionIsAppliedToAsManyArguments) {
    const expr* function = make(k_lambdas, {literal(2), make(k_sub, {index(1), index(0)})});
    EXPECT_EQ(interpreter.interpret(function, {}, {literal(5), literal(2)}), std::optional<const expr*>(literal(3)));
}

TEST_F(ProgInterpreterTest, AFunctionWithoutArgumentsHasNoValue) {
    EXPECT_FALSE(interpreter.interpret(make(k_lambda, {index(0)}), {}, {}).has_value());
}

TEST_F(ProgInterpreterTest, AFunctionOfAnotherArityHasNoValue) {
    EXPECT_FALSE(interpreter.interpret(make(k_lambda, {index(0)}), {}, {literal(1), literal(2)}).has_value());
}

TEST_F(ProgInterpreterTest, DataIsItsOwnValueWhateverTheArguments) {
    EXPECT_EQ(interpreter.interpret(literal(4), {}, {literal(1)}), std::optional<const expr*>(literal(4)));
}

TEST_F(ProgInterpreterTest, ALetBindsAHelperTheBodyApplies) {
    const expr* helper = make(k_lambda, {make(k_add, {index(0), literal(1)})});
    const expr* body = make(k_application, {index(0), literal(4)});
    EXPECT_EQ(interpreter.interpret(make(k_binding, {helper, body}), {}, {}), std::optional<const expr*>(literal(5)));
}

TEST_F(ProgInterpreterTest, AMapRunsItsFunctionOverEveryElement) {
    const expr* program = make(k_map, {make(k_lambda, {make(k_mul, {index(0), index(0)})}), index(0)});
    EXPECT_EQ(interpreter.interpret(program, {list({literal(2), literal(3)})}, {}),
              std::optional<const expr*>(list({literal(4), literal(9)})));
}

TEST_F(ProgInterpreterTest, TheHeadOfAnEmptyListHasNoValue) {
    EXPECT_FALSE(interpreter.interpret(make(k_head, {index(0)}), {list({})}, {}).has_value());
}

TEST_F(ProgInterpreterTest, AFieldIsAnArgumentOfARecord) {
    EXPECT_EQ(interpreter.interpret(make(k_field, {literal(1), index(0)}), {make(k_edge, {literal(5), literal(7)})}, {}),
              std::optional<const expr*>(literal(7)));
}

TEST_F(ProgInterpreterTest, ReachableIsTheSortedNodesReachedOverTheEdges) {
    const expr* graph = list({make(k_edge, {literal(1), literal(2)}), make(k_edge, {literal(0), literal(1)}),
                              make(k_edge, {literal(3), literal(4)})});
    EXPECT_EQ(interpreter.interpret(make(k_reachable, {index(0), literal(0)}), {graph}, {}),
              std::optional<const expr*>(list({literal(0), literal(1), literal(2)})));
}

TEST_F(ProgInterpreterTest, AnyOtherConstructorIsData) {
    EXPECT_EQ(interpreter.interpret(make(k_edge, {index(0), literal(1)}), {literal(2)}, {}),
              std::optional<const expr*>(make(k_edge, {literal(2), literal(1)})));
}

TEST_F(ProgInterpreterTest, ARunPastItsStepsHasNoValue) {
    test_interpreter_t short_run{find_index, find_literal_value, make_literal, make_functor, find_elements,
                                 make_list, find_hole, symbols, 2};
    EXPECT_FALSE(short_run.interpret(make(k_add, {literal(1), literal(2)}), {}, {}).has_value());
    EXPECT_TRUE(interpreter.interpret(make(k_add, {literal(1), literal(2)}), {}, {}).has_value());
}
