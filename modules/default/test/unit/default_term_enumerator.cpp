#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <map>
#include "infrastructure/default_term_enumerator.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockMeasureReference {
    MOCK_METHOD(size_t, measure_reference, (const function_definition&), (const));
};

// Values are ints and bools, printed as such. The vocabulary's definitions are stack-built with test callables:
// `inc` and `succ` add one, `add` adds, `zero` and `another_zero` give 0, `fragile` adds one but fails on 2,
// `from_bool` gives 1 for true and 0 for false, `recorder` gives its argument and records the steps it is handed, and
// `apply` calls the function value it is handed on its int. A reference measures one more than its body's nodes.
struct DefaultTermEnumeratorTest : public ::testing::Test {
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockMeasureReference> measure_reference;

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type nullary_type{.content = function_signature{.parameter_types = {}, .return_type = &int_type}};
    type unary_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type binary_type{
        .content = function_signature{.parameter_types = {&int_type, &int_type}, .return_type = &int_type}};
    type from_bool_type{.content = function_signature{.parameter_types = {&bool_type}, .return_type = &int_type}};
    std::vector<const type*> one_int{&int_type};
    inputs_t one_and_two{{std::any(1)}, {std::any(2)}};
    std::vector<size_t> recorded_steps;

    std::shared_ptr<const function_definition> inc = make_entry(
        "inc", &unary_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(std::any_cast<int>(arguments[0]) + 1); });
    std::shared_ptr<const function_definition> succ = make_entry(
        "succ", &unary_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(std::any_cast<int>(arguments[0]) + 1); });
    std::shared_ptr<const function_definition> add =
        make_entry("add", &binary_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
        });
    std::shared_ptr<const function_definition> zero =
        make_entry("zero", &nullary_type, [](record&, size_t&, const std::any*) { return std::any(0); });
    std::shared_ptr<const function_definition> another_zero =
        make_entry("another_zero", &nullary_type, [](record&, size_t&, const std::any*) { return std::any(0); });
    std::shared_ptr<const function_definition> fragile =
        make_entry("fragile", &unary_type, [](record&, size_t&, const std::any* arguments) {
            const int argument = std::any_cast<int>(arguments[0]);
            if (argument == 2) throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
            return std::any(argument + 1);
        });
    std::shared_ptr<const function_definition> from_bool =
        make_entry("from_bool", &from_bool_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<bool>(arguments[0]) ? 1 : 0);
        });
    type apply_type{
        .content = function_signature{.parameter_types = {&unary_type, &int_type}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> apply =
        make_entry("apply", &apply_type, [](record& owner, size_t& remaining_steps, const std::any* arguments) {
            const function_value& applied = std::any_cast<const function_value&>(arguments[0]);
            return applied.definition->callable(owner, remaining_steps, &arguments[1]);
        });
    std::shared_ptr<const function_definition> recorder =
        make_entry("recorder", &unary_type, [this](record&, size_t& remaining_steps, const std::any* arguments) {
            recorded_steps.push_back(remaining_steps);
            return arguments[0];
        });

    void SetUp() override {
        ON_CALL(print_value, print_value(_, _)).WillByDefault([this](const type* printed, const std::any& value) {
            if (printed == &bool_type) return std::string(std::any_cast<bool>(value) ? "true" : "false");
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(measure_reference, measure_reference(_)).WillByDefault([](const function_definition& referenced) {
            return 1 + (referenced.expression == nullptr ? 0 : referenced.expression->nodes.size());
        });
    }
    static std::shared_ptr<const function_definition> make_entry(std::string name, const type* function_type,
                                                                 function_definition::callable_t callable) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = std::move(callable),
            .expression = nullptr});
    }
    using sut_t = default_term_enumerator<NiceMock<MockPrintValue>, NiceMock<MockMeasureReference>>;
    sut_t make_sut(std::vector<std::shared_ptr<const function_definition>> vocabulary, size_t max_term_size,
                   size_t max_terms, size_t steps_per_call) {
        return make_referencing_sut(std::move(vocabulary), {}, max_term_size, max_terms, steps_per_call);
    }
    sut_t make_referencing_sut(
        std::vector<std::shared_ptr<const function_definition>> vocabulary,
        std::vector<std::shared_ptr<const function_definition>> referenced, size_t max_term_size, size_t max_terms,
        size_t steps_per_call) {
        return sut_t{print_value, measure_reference, std::move(vocabulary), std::move(referenced), max_term_size,
                     max_terms,   steps_per_call};
    }
    // The bank, printed in order: a param as `x<index>`, a reference as `&name`, a call as `name(children)`.
    static std::vector<std::string> print_bank(const std::vector<default_banked_term>& bank) {
        std::vector<std::string> printed;
        for (const default_banked_term& kept : bank)
            printed.push_back(print_term(kept.built));
        return printed;
    }
    static std::string print_term(const term& printed) {
        if (const term::param* const param = std::get_if<term::param>(&printed.content))
            return "x" + std::to_string(param->index);
        if (const term::reference* const reference = std::get_if<term::reference>(&printed.content))
            return "&" + reference->definition->name;
        const term::call& call = std::get<term::call>(printed.content);
        std::string text = call.definition->name;
        if (call.children.empty()) return text;
        text += "(";
        for (size_t index = 0; index < call.children.size(); ++index)
            text += (index == 0 ? "" : ",") + print_term(call.children[index]);
        return text + ")";
    }
};

}

TEST_F(DefaultTermEnumeratorTest, EachInputIsATermOfSizeOneGivingItsColumn) {
    const auto sut = make_sut({}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0"}));
    EXPECT_EQ(bank[0].value_type, &int_type);
    EXPECT_EQ(bank[0].size, 1u);
    EXPECT_EQ(std::any_cast<int>(bank[0].values[0]), 1);
    EXPECT_EQ(std::any_cast<int>(bank[0].values[1]), 2);
}

TEST_F(DefaultTermEnumeratorTest, TermsAreBuiltFromSmallerOnesSmallestFirst) {
    const auto sut = make_sut({inc}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "inc(x0)", "inc(inc(x0))"}));
    EXPECT_EQ(bank[2].size, 3u);
    EXPECT_EQ(std::any_cast<int>(bank[2].values[1]), 4);
}

TEST_F(DefaultTermEnumeratorTest, AnArgumentsSizesAddUpToTheTermsSize) {
    const auto sut = make_sut({add}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "add(x0,x0)"}));
    EXPECT_EQ(bank[1].size, 3u);
    EXPECT_EQ(bank[1].value_type, &int_type);
}

TEST_F(DefaultTermEnumeratorTest, OfTermsThatGiveTheSameValuesOnlyTheFirstIsKept) {
    const auto sut = make_sut({zero, another_zero}, 3, 4000, 1000);
    EXPECT_EQ(print_bank(sut.enumerate_terms({}, {{}})), (std::vector<std::string>{"zero"}));
}

TEST_F(DefaultTermEnumeratorTest, ATermThatRepeatsASmallerOnesValuesIsDropped) {
    const auto sut = make_sut({inc, succ}, 2, 4000, 1000);
    EXPECT_EQ(print_bank(sut.enumerate_terms(one_int, one_and_two)), (std::vector<std::string>{"x0", "inc(x0)"}));
}

TEST_F(DefaultTermEnumeratorTest, ATermWhoseCallFailsOnARowIsDropped) {
    const auto sut = make_sut({fragile, inc}, 2, 4000, 1000);
    EXPECT_EQ(print_bank(sut.enumerate_terms(one_int, one_and_two)), (std::vector<std::string>{"x0", "inc(x0)"}));
}

TEST_F(DefaultTermEnumeratorTest, NoTermLargerThanTheMaxSizeIsBuilt) {
    const auto sut = make_sut({inc}, 2, 4000, 1000);
    EXPECT_EQ(print_bank(sut.enumerate_terms(one_int, one_and_two)), (std::vector<std::string>{"x0", "inc(x0)"}));
}

TEST_F(DefaultTermEnumeratorTest, NoTermIsBuiltOnceTheMaxTermsAreKept) {
    const auto one = make_sut({inc}, 7, 1, 1000);
    EXPECT_EQ(print_bank(one.enumerate_terms(one_int, one_and_two)), (std::vector<std::string>{"x0"}));
    const auto two = make_sut({inc}, 7, 2, 1000);
    EXPECT_EQ(print_bank(two.enumerate_terms(one_int, one_and_two)), (std::vector<std::string>{"x0", "inc(x0)"}));
}

TEST_F(DefaultTermEnumeratorTest, EveryCallIsHandedTheStepsPerCall) {
    const auto sut = make_sut({recorder}, 2, 4000, 5);
    sut.enumerate_terms(one_int, {{std::any(0)}, {std::any(0)}, {std::any(0)}});
    EXPECT_EQ(recorded_steps, (std::vector<size_t>{5, 5, 5}));
}

TEST_F(DefaultTermEnumeratorTest, ADefinitionIsAppliedOnlyToTermsOfTheTypesItTakes) {
    const auto sut = make_sut({from_bool}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(
        {&bool_type, &int_type}, {{std::any(true), std::any(5)}, {std::any(false), std::any(7)}});
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "x1", "from_bool(x0)"}));
    EXPECT_EQ(bank[2].value_type, &int_type);
}

TEST_F(DefaultTermEnumeratorTest, AFunctionTypedInputTakesNoPart) {
    const auto sut = make_sut({inc}, 2, 4000, 1000);
    EXPECT_CALL(print_value, print_value(_, _)).Times(AnyNumber());
    EXPECT_CALL(print_value, print_value(&unary_type, _)).Times(0);
    EXPECT_EQ(print_bank(sut.enumerate_terms({&unary_type, &int_type}, {{std::any(), std::any(5)}})),
              (std::vector<std::string>{"x1", "inc(x1)"}));
}

TEST_F(DefaultTermEnumeratorTest, AReferencedDefinitionIsATermOfSizeOneGivingItAsAFunctionValue) {
    const auto sut = make_referencing_sut({}, {inc}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "&inc"}));
    EXPECT_EQ(bank[1].value_type, &unary_type);
    EXPECT_EQ(bank[1].size, 1u);
    ASSERT_EQ(bank[1].values.size(), 2u);
    const function_value& value = std::any_cast<const function_value&>(bank[1].values[1]);
    EXPECT_EQ(value.definition, inc);
    EXPECT_TRUE(value.captured.empty());
}

TEST_F(DefaultTermEnumeratorTest, ReferencesAreNeitherPrintedNorDeduplicated) {
    const auto sut = make_referencing_sut({}, {inc, succ, inc}, 3, 4000, 1000);
    EXPECT_CALL(print_value, print_value(_, _)).Times(AnyNumber());
    EXPECT_CALL(print_value, print_value(&unary_type, _)).Times(0);
    EXPECT_EQ(print_bank(sut.enumerate_terms(one_int, one_and_two)),
              (std::vector<std::string>{"x0", "&inc", "&succ", "&inc"}));
}

TEST_F(DefaultTermEnumeratorTest, AReferenceIsAnArgumentToADefinitionTakingAFunction) {
    const auto sut = make_referencing_sut({apply}, {inc}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "&inc", "apply(&inc,x0)"}));
    EXPECT_EQ(bank[2].size, 3u);
    EXPECT_EQ(std::any_cast<int>(bank[2].values[1]), 3);
}

TEST_F(DefaultTermEnumeratorTest, ReferencesDoNotCountTowardTheMaxTerms) {
    const auto sut = make_referencing_sut({inc}, {succ}, 7, 2, 1000);
    EXPECT_EQ(print_bank(sut.enumerate_terms(one_int, one_and_two)),
              (std::vector<std::string>{"x0", "&succ", "inc(x0)"}));
}

TEST_F(DefaultTermEnumeratorTest, AReferenceToADefinitionWithABodyIsSizedOneMoreThanItsBody) {
    std::map<node_id, node> nodes{{0, node{.content = node::param{.index = 0}}},
                                  {1, node{.content = node::param{.index = 0}}}};
    const std::shared_ptr<const function_definition> bodied = std::make_shared<const function_definition>(
        function_definition{.name = "bodied", .function_type = &unary_type, .callable = inc->callable,
                            .expression = std::make_shared<expression>(
                                ::expression{.parameter_types = {&int_type}, .root = 0, .nodes = std::move(nodes)})});
    const auto sut = make_referencing_sut({apply}, {bodied}, 5, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "&bodied", "apply(&bodied,x0)"}));
    EXPECT_EQ(bank[1].size, 3u);
    EXPECT_EQ(bank[2].size, 5u);
}

TEST_F(DefaultTermEnumeratorTest, AReferenceLargerThanTheMaxTermSizeIsLeftOut) {
    std::map<node_id, node> nodes{{0, node{.content = node::param{.index = 0}}},
                                  {1, node{.content = node::param{.index = 0}}}};
    const std::shared_ptr<const function_definition> bodied = std::make_shared<const function_definition>(
        function_definition{.name = "bodied", .function_type = &unary_type, .callable = inc->callable,
                            .expression = std::make_shared<expression>(
                                ::expression{.parameter_types = {&int_type}, .root = 0, .nodes = std::move(nodes)})});
    const auto sut = make_referencing_sut({}, {bodied}, 2, 4000, 1000);
    EXPECT_EQ(print_bank(sut.enumerate_terms(one_int, one_and_two)), (std::vector<std::string>{"x0"}));
}

TEST_F(DefaultTermEnumeratorTest, AReferenceIsBankedAtTheSizeItsMeasurerGives) {
    ON_CALL(measure_reference, measure_reference(_)).WillByDefault(::testing::Return(2));
    const auto sut = make_referencing_sut({apply}, {inc}, 3, 4000, 1000);
    const std::vector<default_banked_term> bank = sut.enumerate_terms(one_int, one_and_two);
    ASSERT_EQ(print_bank(bank), (std::vector<std::string>{"x0", "&inc"}));
    EXPECT_EQ(bank[1].size, 2u);
}
