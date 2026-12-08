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
#include "synthesizers/enumerating_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Return;

struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>));
};

using test_enumerating_synthesizer_t =
    enumerating_synthesizer<NiceMock<MockPrintValue>, NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;

// Values are ints and bools, printed as such. The term writer records each term it is handed and gives `written`;
// the definition maker gives `made`. The vocabulary's definitions are ints and bools under small function types:
// `inc` and `succ` add one, `add` adds, `three`, `zero` and `another_zero` are constants, `wrap` adds ten and counts
// its calls, `fragile` adds one but fails on 2, `from_bool` gives 1 for true and 0 for false, and `recorder` gives
// its argument and records the steps it was handed.
struct EnumeratingSynthesizerTest : public ::testing::Test {
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type nullary_type{.content = function_signature{.parameter_types = {}, .return_type = &int_type}};
    type unary_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type binary_type{
        .content = function_signature{.parameter_types = {&int_type, &int_type}, .return_type = &int_type}};
    type from_bool_type{.content = function_signature{.parameter_types = {&bool_type}, .return_type = &int_type}};
    function_signature unary_signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        expression{.parameter_types = {}, .root = 1, .nodes = {}});
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "enumerated", .function_type = nullptr, .callable = {}, .expression = written});
    size_t wrap_calls;
    std::vector<size_t> recorded_steps;
    std::vector<term> terms;

    std::shared_ptr<const function_definition> inc = make_vocabulary_entry(
        "inc", &unary_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(std::any_cast<int>(arguments[0]) + 1); });
    std::shared_ptr<const function_definition> succ = make_vocabulary_entry(
        "succ", &unary_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(std::any_cast<int>(arguments[0]) + 1); });
    std::shared_ptr<const function_definition> add = make_vocabulary_entry(
        "add", &binary_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
        });
    std::shared_ptr<const function_definition> three = make_vocabulary_entry(
        "three", &nullary_type, [](record&, size_t&, const std::any*) { return std::any(3); });
    std::shared_ptr<const function_definition> zero = make_vocabulary_entry(
        "zero", &nullary_type, [](record&, size_t&, const std::any*) { return std::any(0); });
    std::shared_ptr<const function_definition> another_zero = make_vocabulary_entry(
        "another_zero", &nullary_type, [](record&, size_t&, const std::any*) { return std::any(0); });
    std::shared_ptr<const function_definition> wrap = make_vocabulary_entry(
        "wrap", &unary_type, [this](record&, size_t&, const std::any* arguments) {
            ++wrap_calls;
            return std::any(std::any_cast<int>(arguments[0]) + 10);
        });
    std::shared_ptr<const function_definition> fragile = make_vocabulary_entry(
        "fragile", &unary_type, [](record&, size_t&, const std::any* arguments) {
            const int argument = std::any_cast<int>(arguments[0]);
            if (argument == 2)
                throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
            return std::any(argument + 1);
        });
    std::shared_ptr<const function_definition> from_bool = make_vocabulary_entry(
        "from_bool", &from_bool_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(std::any_cast<bool>(arguments[0]) ? 1 : 0); });
    std::shared_ptr<const function_definition> recorder = make_vocabulary_entry(
        "recorder", &unary_type, [this](record&, size_t& remaining_steps, const std::any* arguments) {
            recorded_steps.push_back(remaining_steps);
            return arguments[0];
        });

    void SetUp() override {
        wrap_calls = 0;
        ON_CALL(print_value, print_value(_, _)).WillByDefault([this](const type* printed, const std::any& value) {
            if (printed == &bool_type) return std::string(std::any_cast<bool>(value) ? "true" : "false");
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            terms.push_back(built);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static std::shared_ptr<const function_definition> make_vocabulary_entry(std::string name,
                                                                            const type* function_type,
                                                                            function_definition::callable_t callable) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = std::move(callable),
            .expression = nullptr});
    }
    test_enumerating_synthesizer_t make_sut(std::vector<std::shared_ptr<const function_definition>> vocabulary,
                                            size_t max_term_size, size_t max_terms, size_t steps_per_call) {
        return test_enumerating_synthesizer_t{print_value,   write_term, make_definition, std::move(vocabulary),
                                              max_term_size, max_terms,  steps_per_call};
    }
    // Rows of an int -> int function given by its outputs on 1, 2 and 5.
    static std::vector<example> make_rows(int on_one, int on_two, int on_five) {
        return {example{.inputs = {std::any(1)}, .output = std::any(on_one)},
                example{.inputs = {std::any(2)}, .output = std::any(on_two)},
                example{.inputs = {std::any(5)}, .output = std::any(on_five)}};
    }
    // The written term, printed: a param as `x<index>`, a call as `name(children)`, a reference as `&name`.
    std::string print_written() const {
        if (terms.size() != 1) return "<" + std::to_string(terms.size()) + " terms written>";
        return print_term(terms[0]);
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

TEST_F(EnumeratingSynthesizerTest, NoRowsGiveNoTerm) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 4000, 1000);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(unary_signature, {}), nullptr);
}

TEST_F(EnumeratingSynthesizerTest, AFunctionTypedOutputGivesNoTerm) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 4000, 1000);
    const function_signature gives_function{.parameter_types = {&int_type}, .return_type = &unary_type};
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(gives_function, make_rows(1, 2, 5)), nullptr);
}

TEST_F(EnumeratingSynthesizerTest, AnArgumentThatGivesTheOutputsIsTheTerm) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 4000, 1000);
    EXPECT_EQ(sut.synthesize(unary_signature, make_rows(1, 2, 5)), made);
    EXPECT_EQ(print_written(), "x0");
}

TEST_F(EnumeratingSynthesizerTest, TheTermIsWrittenOverTheSignaturesParametersAndNamedEnumerated) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 4000, 1000);
    EXPECT_CALL(write_term, write_term(unary_signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("enumerated", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(unary_signature, make_rows(2, 3, 6)), made);
}

TEST_F(EnumeratingSynthesizerTest, TheSmallestTermThatGivesTheOutputsIsFound) {
    test_enumerating_synthesizer_t sut = make_sut({inc, add, three}, 7, 4000, 1000);
    ASSERT_EQ(sut.synthesize(unary_signature, make_rows(4, 5, 8)), made);
    EXPECT_EQ(print_written(), "add(x0,three)");
}

TEST_F(EnumeratingSynthesizerTest, TermsAreBuiltFromSmallerOnes) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 4000, 1000);
    ASSERT_EQ(sut.synthesize(unary_signature, make_rows(4, 5, 8)), made);
    EXPECT_EQ(print_written(), "inc(inc(inc(x0)))");
}

TEST_F(EnumeratingSynthesizerTest, OfTermsThatGiveTheSameValuesOnlyTheFirstIsKept) {
    test_enumerating_synthesizer_t sut = make_sut({zero, another_zero, wrap}, 7, 4000, 1000);
    const function_signature constant_signature{.parameter_types = {}, .return_type = &int_type};
    ASSERT_EQ(sut.synthesize(constant_signature, {example{.inputs = {}, .output = std::any(20)}}), made);
    EXPECT_EQ(print_written(), "wrap(wrap(zero))");
    EXPECT_EQ(wrap_calls, 2u);
}

TEST_F(EnumeratingSynthesizerTest, OfDefinitionsThatGiveTheSameValuesTheFirstInTheVocabularyIsUsed) {
    test_enumerating_synthesizer_t sut = make_sut({inc, succ}, 7, 4000, 1000);
    ASSERT_EQ(sut.synthesize(unary_signature, make_rows(2, 3, 6)), made);
    EXPECT_EQ(print_written(), "inc(x0)");
}

TEST_F(EnumeratingSynthesizerTest, ATermWhoseCallFailsOnARowIsDropped) {
    test_enumerating_synthesizer_t sut = make_sut({fragile, inc}, 7, 4000, 1000);
    ASSERT_EQ(sut.synthesize(unary_signature, make_rows(2, 3, 6)), made);
    EXPECT_EQ(print_written(), "inc(x0)");
}

TEST_F(EnumeratingSynthesizerTest, NoTermWithinTheMaxSizeGivesNothing) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 3, 4000, 1000);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(unary_signature, make_rows(4, 5, 8)), nullptr);
}

TEST_F(EnumeratingSynthesizerTest, ATermOfExactlyTheMaxSizeIsFound) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 4, 4000, 1000);
    ASSERT_EQ(sut.synthesize(unary_signature, make_rows(4, 5, 8)), made);
    EXPECT_EQ(print_written(), "inc(inc(inc(x0)))");
}

TEST_F(EnumeratingSynthesizerTest, NoTermIsBuiltOnceTheMaxTermsAreKept) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 1, 1000);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(unary_signature, make_rows(2, 3, 6)), nullptr);
}

TEST_F(EnumeratingSynthesizerTest, ATermKeptWithinTheMaxTermsIsFound) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 2, 1000);
    ASSERT_EQ(sut.synthesize(unary_signature, make_rows(2, 3, 6)), made);
    EXPECT_EQ(print_written(), "inc(x0)");
}

TEST_F(EnumeratingSynthesizerTest, EveryCallIsHandedTheStepsPerCall) {
    test_enumerating_synthesizer_t sut = make_sut({recorder}, 2, 4000, 5);
    sut.synthesize(unary_signature, make_rows(0, 0, 0));
    EXPECT_EQ(recorded_steps, (std::vector<size_t>{5, 5, 5}));
}

TEST_F(EnumeratingSynthesizerTest, ADefinitionIsAppliedOnlyToTermsOfTheTypesItTakes) {
    test_enumerating_synthesizer_t sut = make_sut({from_bool}, 7, 4000, 1000);
    const function_signature mixed{.parameter_types = {&bool_type, &int_type}, .return_type = &int_type};
    ASSERT_EQ(sut.synthesize(mixed, {example{.inputs = {std::any(true), std::any(5)}, .output = std::any(1)},
                                     example{.inputs = {std::any(false), std::any(7)}, .output = std::any(0)}}),
              made);
    EXPECT_EQ(print_written(), "from_bool(x0)");
}

TEST_F(EnumeratingSynthesizerTest, AFunctionTypedArgumentTakesNoPart) {
    test_enumerating_synthesizer_t sut = make_sut({inc}, 7, 4000, 1000);
    const function_signature takes_function{.parameter_types = {&unary_type, &int_type}, .return_type = &int_type};
    EXPECT_CALL(print_value, print_value(_, _)).Times(AnyNumber());
    EXPECT_CALL(print_value, print_value(&unary_type, _)).Times(0);
    ASSERT_EQ(sut.synthesize(takes_function, {example{.inputs = {std::any(), std::any(5)}, .output = std::any(6)}}),
              made);
    EXPECT_EQ(print_written(), "inc(x1)");
}
