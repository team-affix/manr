#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/prog_enumerator.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_symbols.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockInterpret {
    MOCK_METHOD(std::optional<const expr*>, interpret,
                (const expr*, (const std::vector<const expr*>&), (const std::vector<const expr*>&)));
};
struct MockMatchRelation {
    MOCK_METHOD(bool, match, (uint8_t, const expr*, const expr*), (const));
};
struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};
struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};
struct MockMakeIndex {
    MOCK_METHOD(const expr*, make_index, (size_t));
};
struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, (const std::vector<const expr*>&)));
};
struct MockFindElements {
    MOCK_METHOD(std::optional<std::vector<const expr*>>, find_elements, (const expr*));
};
struct MockMakeLambda {
    MOCK_METHOD(const expr*, make_lambda, (size_t, const expr*));
};
struct MockMeasureCost {
    MOCK_METHOD(size_t, measure_cost, (const expr*));
};

constexpr uint32_t k_lambda = 36;
constexpr uint32_t k_frame = 60;
constexpr uint32_t k_marker = 61;

using test_enumerator_t = prog_enumerator<MockInterpret, MockMatchRelation, MockFindLiteralValue, MockMakeLiteral,
                                          MockMakeIndex, MockMakeFunctor, MockFindElements, MockMakeLambda,
                                          MockMeasureCost>;

// indices `#k` are nullary functors of id 50 + k; literals are nullary functors whose id is their value plus 100; a
// frame `k_frame(x)` is x plus one; any other term has no value
struct ProgEnumeratorTest : ::testing::Test {
    ProgEnumeratorTest() {
        ON_CALL(interpret, interpret(_, _, _))
            .WillByDefault([this](const expr* e, const std::vector<const expr*>& env, const std::vector<const expr*>&) {
                return evaluate(e, env);
            });
        ON_CALL(match_relation, match(_, _, _)).WillByDefault([](uint8_t, const expr* value, const expr* wanted) {
            return value == wanted;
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
        ON_CALL(make_index, make_index(_)).WillByDefault([this](size_t position) {
            return pool.make_functor(static_cast<uint32_t>(50 + position), {});
        });
        ON_CALL(make_functor, make_functor(_, _)).WillByDefault(
            [this](uint32_t id, const std::vector<const expr*>& args) { return pool.make_functor(id, args); });
        ON_CALL(find_elements, find_elements(_)).WillByDefault(Return(std::nullopt));
        ON_CALL(make_lambda, make_lambda(_, _)).WillByDefault([this](size_t, const expr* body) {
            return pool.make_functor(k_lambda, {body});
        });
        ON_CALL(measure_cost, measure_cost(_)).WillByDefault(Return(3));
    }
    std::optional<const expr*> evaluate(const expr* e, const std::vector<const expr*>& env) {
        const expr::functor& functor = std::get<expr::functor>(e->content);
        const bool index = functor.args.empty() && functor.id >= 50 && functor.id < 60;
        if (index && functor.id - 50 < env.size())
            return env[env.size() - 1 - (functor.id - 50)];
        if (functor.args.empty() && functor.id >= 100)
            return e;
        if (functor.id != k_frame)
            return std::nullopt;
        const std::optional<const expr*> inner = evaluate(functor.args[0], env);
        if (!inner.has_value())
            return std::nullopt;
        return pool.make_functor(std::get<expr::functor>(inner.value()->content).id + 1, {});
    }
    const expr* literal(int value) { return pool.make_functor(static_cast<uint32_t>(value + 100), {}); }
    const expr* index(uint32_t position) { return pool.make_functor(50 + position, {}); }

    expr_pool pool{};
    prog_symbols symbols{.add = 1, .sub = 2, .mul = 3, .pow = 4, .mod = 5, .max = 6, .min = 7, .less = 8,
                         .less_equal = 9, .equal = 10, .conjunction = 11, .disjunction = 12, .negation = 13,
                         .piecewise = 14, .region = 15, .nil = 16, .cons = 17, .head = 18, .tail = 19, .length = 20,
                         .reverse = 21, .append = 22, .sort = 23, .unique = 24, .member = 25, .map = 26,
                         .filter = 27, .fold = 28, .scan = 29, .zip_with = 30, .leaf = 31, .node = 32,
                         .tree_fold = 33, .field = 34, .reachable = 35, .lambda = k_lambda, .lambdas = 37,
                         .application = 38, .binding = 39, .point = 40};
    ::testing::NiceMock<MockInterpret> interpret;
    ::testing::NiceMock<MockMatchRelation> match_relation;
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    ::testing::NiceMock<MockMakeLiteral> make_literal;
    ::testing::NiceMock<MockMakeIndex> make_index;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    ::testing::NiceMock<MockFindElements> find_elements;
    ::testing::NiceMock<MockMakeLambda> make_lambda;
    ::testing::NiceMock<MockMeasureCost> measure_cost;
    test_enumerator_t enumerator{interpret,     match_relation, find_literal_value, make_literal, make_index,
                                 make_functor,  find_elements,  make_lambda,        measure_cost, symbols};
};

}

TEST_F(ProgEnumeratorTest, AProgramIsTheFirstTermThatMeetsEveryProbe) {
    const prog_spec spec{.envs = {{literal(3)}, {literal(5)}, {literal(7)}},
                         .outputs = {literal(3), literal(5), literal(7)},
                         .relation = k_prog_relation_equal};
    const std::optional<const expr*> found = enumerator.enumerate(prog_enumeration{
        .envs = spec.envs, .exemplars = spec.outputs, .spec = spec, .frames = {}, .marker = nullptr,
        .max_size = 15, .max_terms = 1000});
    EXPECT_EQ(found, std::optional<const expr*>(index(0)));
}

TEST_F(ProgEnumeratorTest, AProgramMustAlsoMeetTheEnvironmentsPastTheProbes) {
    const prog_spec spec{.envs = {{literal(3)}, {literal(5)}},
                         .outputs = {literal(3), literal(6)},
                         .relation = k_prog_relation_equal};
    const std::optional<const expr*> found = enumerator.enumerate(prog_enumeration{
        .envs = {spec.envs[0]}, .exemplars = spec.outputs, .spec = spec, .frames = {}, .marker = nullptr,
        .max_size = 15, .max_terms = 200});
    EXPECT_FALSE(found.has_value());
}

TEST_F(ProgEnumeratorTest, AHoleIsFilledByTheFirstContentWhoseFrameMeetsTheSpecification) {
    const expr* marker = pool.make_functor(k_marker, {});
    const expr* frame = pool.make_functor(k_frame, {marker});
    const prog_spec spec{.envs = {{literal(3)}, {literal(5)}},
                         .outputs = {literal(4), literal(6)},
                         .relation = k_prog_relation_equal};
    const std::optional<const expr*> found = enumerator.enumerate(prog_enumeration{
        .envs = spec.envs, .exemplars = {literal(0)}, .spec = spec, .frames = {frame}, .marker = marker,
        .max_size = 8, .max_terms = 1000});
    EXPECT_EQ(found, std::optional<const expr*>(pool.make_functor(k_frame, {index(0)})));
}

TEST_F(ProgEnumeratorTest, AResultOfNoKnownTypeIsNotSearched) {
    const expr* unknown = pool.make_functor(90, {});
    const prog_spec spec{.envs = {{literal(3)}}, .outputs = {unknown}, .relation = k_prog_relation_equal};
    EXPECT_CALL(interpret, interpret(_, _, _)).Times(0);
    EXPECT_FALSE(enumerator.enumerate(prog_enumeration{.envs = spec.envs, .exemplars = spec.outputs, .spec = spec,
                                                       .frames = {}, .marker = nullptr, .max_size = 15,
                                                       .max_terms = 1000})
                     .has_value());
}

TEST_F(ProgEnumeratorTest, EnvironmentsOfDifferentLengthsAreNotSearched) {
    const prog_spec spec{.envs = {{literal(3)}, {literal(3), literal(5)}},
                         .outputs = {literal(3), literal(3)},
                         .relation = k_prog_relation_equal};
    EXPECT_CALL(interpret, interpret(_, _, _)).Times(0);
    EXPECT_FALSE(enumerator.enumerate(prog_enumeration{.envs = spec.envs, .exemplars = spec.outputs, .spec = spec,
                                                       .frames = {}, .marker = nullptr, .max_size = 15,
                                                       .max_terms = 1000})
                     .has_value());
}
