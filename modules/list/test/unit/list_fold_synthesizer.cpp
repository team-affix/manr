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
#include "synthesizers/list_fold_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature (integer, list) → integer. Steps are stack-built definitions with test callables: `add`, `multiply`,
// `left` (the value so far) and `right` (the element). The literal maker names each literal by its value; the term
// writer keeps the term it is handed. The enumerator gives the fixture's bank, empty unless a test fills it.
struct ListFoldSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type list_type{.content = std::type_index(typeid(integer_list))};
    std::shared_ptr<const function_definition> fold = make_step("fold", {});
    std::shared_ptr<const function_definition> add =
        make_step("add", [](record&, size_t&, const std::any* arguments) {
            return std::any(integer(std::any_cast<const integer&>(arguments[0]) +
                                    std::any_cast<const integer&>(arguments[1])));
        });
    std::shared_ptr<const function_definition> multiply =
        make_step("multiply", [](record&, size_t&, const std::any* arguments) {
            return std::any(integer(std::any_cast<const integer&>(arguments[0]) *
                                    std::any_cast<const integer&>(arguments[1])));
        });
    std::shared_ptr<const function_definition> left =
        make_step("left", [](record&, size_t&, const std::any* arguments) { return arguments[0]; });
    std::shared_ptr<const function_definition> right =
        make_step("right", [](record&, size_t&, const std::any* arguments) { return arguments[1]; });
    std::shared_ptr<const function_definition> failing =
        make_step("failing", [](record&, size_t&, const std::any*) -> std::any {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        });

    function_signature signature{.parameter_types = {&integer_type, &list_type}, .return_type = &integer_type};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_step("folded", {});
    term handed{.content = term::param{.index = 99}};
    bank_t bank;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([](const type*, std::any value) {
            return make_step(std::any_cast<const integer&>(value).str(), {});
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& written_term) {
            handed = written_term;
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static std::shared_ptr<const function_definition> make_step(std::string name,
                                                                 function_definition::callable_t callable) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = std::move(callable), .expression = nullptr});
    }
    using sut_t = list_fold_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockMakeLiteral>,
                                        NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;
    sut_t make_sut(std::vector<std::shared_ptr<const function_definition>> steps, std::vector<integer> starts) {
        return sut_t{enumerate_terms, make_literal,      write_term, make_definition, &integer_type, &list_type,
                     fold,            std::move(steps), std::move(starts), 1000, 5};
    }
    // A banked step term of the given type and size, a call naming `enumerated`.
    default_banked_term make_banked(const type* value_type, size_t size) const {
        return default_banked_term{.built = term{.content = term::call{.definition = make_step("enumerated", {}),
                                                                .children = {}}},
                           .value_type = value_type,
                           .values = {},
                           .size = size};
    }
    static example make_row(integer_list list, int output) {
        return example{.inputs = {std::any(integer(0)), std::any(std::move(list))},
                       .output = std::any(integer(output))};
    }
    // The fold's step and start, as names.
    std::pair<std::string, std::string> chosen() const {
        const term::call& folded = std::get<term::call>(handed.content);
        return {std::get<term::reference>(folded.children[0].content).definition->name,
                std::get<term::call>(folded.children[1].content).definition->name};
    }
};

}

TEST_F(ListFoldSynthesizerTest, FoldsTheStepFromTheStartOverTheListInput) {
    const sut_t sut = make_sut({add}, {integer(0)});
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1), integer(2), integer(3)}, 6)}), made);
    const term::call& folded = std::get<term::call>(handed.content);
    EXPECT_EQ(folded.definition, fold);
    ASSERT_EQ(folded.children.size(), 3u);
    EXPECT_EQ(std::get<term::reference>(folded.children[0].content).definition, add);
    const term::call& start = std::get<term::call>(folded.children[1].content);
    EXPECT_EQ(start.definition->name, "0");
    EXPECT_TRUE(start.children.empty());
    EXPECT_EQ(std::get<term::param>(folded.children[2].content).index, 1u);
}

TEST_F(ListFoldSynthesizerTest, TheStartIsALiteralOfTheIntegerType) {
    const sut_t sut = make_sut({add}, {integer(4)});
    EXPECT_CALL(make_literal, make_literal(&integer_type, _)).WillOnce([](const type*, std::any value) {
        EXPECT_EQ(std::any_cast<const integer&>(value), integer(4));
        return make_step("4", {});
    });
    sut.synthesize(signature, {make_row({integer(1)}, 5)});
}

TEST_F(ListFoldSynthesizerTest, TheFirstStartThatFitsEveryRowIsChosen) {
    const sut_t sut = make_sut({multiply}, {integer(0), integer(2), integer(1)});
    sut.synthesize(signature, {make_row({integer(2), integer(3)}, 12), make_row({}, 2)});
    EXPECT_EQ(chosen(), (std::pair<std::string, std::string>{"multiply", "2"}));
}

TEST_F(ListFoldSynthesizerTest, TheFirstStepThatFitsEveryRowIsChosen) {
    const sut_t sut = make_sut({add, multiply}, {integer(1)});
    sut.synthesize(signature, {make_row({integer(2), integer(3)}, 6), make_row({integer(4)}, 4)});
    EXPECT_EQ(chosen(), (std::pair<std::string, std::string>{"multiply", "1"}));
}

TEST_F(ListFoldSynthesizerTest, EveryStartIsTriedWithOneStepBeforeTheNextStep) {
    // left fits from 5, right fits from 0: the first step wins over the first start.
    const sut_t sut = make_sut({left, right}, {integer(0), integer(5)});
    sut.synthesize(signature, {make_row({integer(5)}, 5)});
    EXPECT_EQ(chosen(), (std::pair<std::string, std::string>{"left", "5"}));
}

TEST_F(ListFoldSynthesizerTest, EachStepIsHandedTheValueSoFarThenTheElement) {
    const sut_t sut = make_sut({right}, {integer(0)});
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1), integer(9)}, 9)}), made);
}

TEST_F(ListFoldSynthesizerTest, AStepThatFailsToEvaluateIsDropped) {
    const sut_t sut = make_sut({failing, add}, {integer(0)});
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1), integer(2)}, 3)}), made);
    EXPECT_EQ(chosen().first, "add");
}

TEST_F(ListFoldSynthesizerTest, AFailingStepIsNeverRunOnAnEmptyList) {
    const sut_t sut = make_sut({failing}, {integer(3)});
    EXPECT_EQ(sut.synthesize(signature, {make_row({}, 3)}), made);
    EXPECT_EQ(chosen().first, "failing");
}

TEST_F(ListFoldSynthesizerTest, EveryStepCallGetsTheStepsPerCallAndAFreshRecord) {
    std::vector<size_t> remaining_seen;
    std::vector<size_t> record_steps_seen;
    const std::shared_ptr<const function_definition> counting =
        make_step("counting", [&](record& owner, size_t& remaining_steps, const std::any* arguments) {
            remaining_seen.push_back(remaining_steps);
            record_steps_seen.push_back(owner.steps);
            remaining_steps = 0;
            owner.steps = 5;
            return arguments[1];
        });
    const sut_t sut{enumerate_terms, make_literal, write_term, make_definition, &integer_type, &list_type, fold,
                    {counting},      {integer(0)}, 7,          5};
    sut.synthesize(signature, {make_row({integer(1), integer(2), integer(3)}, 3)});
    EXPECT_EQ(remaining_seen, (std::vector<size_t>{7, 7, 7}));
    EXPECT_EQ(record_steps_seen, (std::vector<size_t>{0, 0, 0}));
}

TEST_F(ListFoldSynthesizerTest, MakesTheFoldedDefinitionOverTheSignaturesParameters) {
    const sut_t sut = make_sut({add}, {integer(0)});
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("folded", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1)}, 1)}), made);
}

TEST_F(ListFoldSynthesizerTest, NoStepAndStartThatFitGiveNothing) {
    const sut_t sut = make_sut({add, multiply}, {integer(0), integer(1)});
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(2), integer(3)}, 100)}), nullptr);
}

TEST_F(ListFoldSynthesizerTest, AStepAndStartMustFitEveryRow) {
    const sut_t sut = make_sut({add}, {integer(0)});
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1)}, 1), make_row({integer(2)}, 3)}), nullptr);
}

TEST_F(ListFoldSynthesizerTest, NoRowsGiveNothing) {
    const sut_t sut = make_sut({add}, {integer(0)});
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(ListFoldSynthesizerTest, ANonIntegerReturnTypeGivesNothing) {
    const sut_t sut = make_sut({left}, {integer(0)});
    const function_signature list_signature{.parameter_types = {&list_type}, .return_type = &list_type};
    const std::vector<example> rows{example{.inputs = {std::any(integer_list{})}, .output = std::any(integer_list{})}};
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(list_signature, rows), nullptr);
}

TEST_F(ListFoldSynthesizerTest, NoListInputGivesNothing) {
    const sut_t sut = make_sut({left}, {integer(0)});
    const function_signature integer_input{.parameter_types = {&integer_type}, .return_type = &integer_type};
    const std::vector<example> rows{example{.inputs = {std::any(integer(0))}, .output = std::any(integer(0))}};
    EXPECT_EQ(sut.synthesize(integer_input, rows), nullptr);
}

TEST_F(ListFoldSynthesizerTest, ALaterListInputIsTriedWhenTheFirstFitsNothing) {
    const sut_t sut = make_sut({add}, {integer(0)});
    const function_signature two_lists{.parameter_types = {&list_type, &list_type}, .return_type = &integer_type};
    const std::vector<example> rows{
        example{.inputs = {std::any(integer_list{integer(1)}), std::any(integer_list{integer(2), integer(3)})},
                .output = std::any(integer(5))}};
    EXPECT_EQ(sut.synthesize(two_lists, rows), made);
    EXPECT_EQ(std::get<term::param>(std::get<term::call>(handed.content).children[2].content).index, 1u);
}

TEST_F(ListFoldSynthesizerTest, AnEnumeratedStepIsWrittenAsAHelperAndFoldedWhenNoGivenStepFits) {
    bank = {make_banked(&integer_type, 3)};
    const std::shared_ptr<const function_definition> doubled_plus =
        make_step("step", [](record&, size_t&, const std::any* arguments) {
            return std::any(integer(2 * std::any_cast<const integer&>(arguments[0]) +
                                    std::any_cast<const integer&>(arguments[1])));
        });
    ON_CALL(make_definition, make_definition("step", written)).WillByDefault(Return(doubled_plus));
    const sut_t sut = make_sut({add}, {integer(0)});
    // 2·(2·(2·0 + 1) + 0) + 1 = 5: binary digits.
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1), integer(0), integer(1)}, 5)}), made);
    EXPECT_EQ(chosen(), (std::pair<std::string, std::string>{"step", "0"}));
}

TEST_F(ListFoldSynthesizerTest, StepsAreEnumeratedOverTwoIntegersOnAGridOfAccumulatorsAndElements) {
    EXPECT_CALL(enumerate_terms,
                enumerate_terms(std::vector<const type*>{&integer_type, &integer_type}, _))
        .WillOnce([this](const std::vector<const type*>&, const inputs_t& grid) -> shared_bank_t {
            EXPECT_EQ(grid.size(), 49u);
            EXPECT_EQ(std::any_cast<const integer&>(grid.front()[0]), integer(-3));
            EXPECT_EQ(std::any_cast<const integer&>(grid.back()[1]), integer(3));
            return std::make_shared<const bank_t>(bank);
        });
    const sut_t sut = make_sut({}, {integer(0)});
    sut.synthesize(signature, {make_row({integer(1)}, 100)});
}

TEST_F(ListFoldSynthesizerTest, AnEnumeratedTermOfAnotherTypeOrOutsideTheStepSizesIsNoStep) {
    bank = {make_banked(&list_type, 3), make_banked(&integer_type, 2), make_banked(&integer_type, 6)};
    EXPECT_CALL(make_definition, make_definition("step", _)).Times(0);
    const sut_t sut = make_sut({}, {integer(0)});
    EXPECT_EQ(sut.synthesize(signature, {make_row({integer(1)}, 100)}), nullptr);
}

TEST_F(ListFoldSynthesizerTest, NoListInputEnumeratesNothing) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    const sut_t sut = make_sut({}, {integer(0)});
    const function_signature integer_input{.parameter_types = {&integer_type}, .return_type = &integer_type};
    sut.synthesize(integer_input, {example{.inputs = {std::any(integer(0))}, .output = std::any(integer(0))}});
}
