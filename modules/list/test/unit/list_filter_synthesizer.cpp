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
#include "synthesizers/list_filter_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;

struct MockCollectCandidates {
    MOCK_METHOD(std::vector<definition_t>, collect_candidates, (const function_signature&, const std::vector<example>&),
                (const));
};
struct MockSynthesizeLookup {
    MOCK_METHOD(definition_t, synthesize, (const function_signature&, const std::vector<example>&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>), ());
};

using sut_t = list_filter_synthesizer<NiceMock<MockCollectCandidates>, NiceMock<MockSynthesizeLookup>,
                                      NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;

// Keeping the positive elements: [3, -1, 2] → [3, 2], [-4] → [], [5, 0] → [5]. Tests are primitives with real
// callables; the written term is told by the name of the test it references.
struct ListFilterSynthesizerTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockSynthesizeLookup> synthesize_lookup;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type integer_type{.content = std::type_index(typeid(integer))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    type list_type{.content = std::type_index(typeid(integer_list))};
    definition_t filter = make_test("filter", 0);
    sut_t sut{collect_candidates, synthesize_lookup, write_term, make_definition, &integer_type, &boolean_type,
              &list_type, filter, 100};

    function_signature signature{.parameter_types = {&list_type}, .return_type = &list_type};
    std::vector<example> rows{row({3, -1, 2}, {3, 2}), row({-4}, {}), row({5, 0}, {5})};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    definition_t made = make_test("filtered", 0);
    std::string handed;

    void SetUp() override {
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            const term::call& call = std::get<term::call>(built.content);
            handed = std::get<term::reference>(call.children[0].content).definition->name;
            EXPECT_EQ(call.definition, filter);
            EXPECT_EQ(std::get<term::param>(call.children[1].content).index, 0u);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static example row(std::vector<int> input, std::vector<int> output) {
        integer_list input_list;
        for (const int element : input) input_list.push_back(integer(element));
        integer_list output_list;
        for (const int element : output) output_list.push_back(integer(element));
        return example{.inputs = {std::any(input_list)}, .output = std::any(output_list)};
    }
    // A primitive test keeping elements above `bound`.
    static definition_t make_test(std::string name, int bound) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .function_type = nullptr,
            .callable = [bound](record&, size_t&, const std::any* arguments) -> std::any {
                return std::any(std::any_cast<const integer&>(arguments[0]) > bound);
            },
            .expression = nullptr});
    }
};

}

TEST_F(ListFilterSynthesizerTest, AnOutputThatIsNoListGivesNothing) {
    const function_signature to_integer{.parameter_types = {&list_type}, .return_type = &integer_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(to_integer, rows), nullptr);
}

TEST_F(ListFilterSynthesizerTest, AnOutputThatIsNotTheInputWithElementsDroppedGivesNothing) {
    rows.push_back(row({1, 2}, {2, 1}));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListFilterSynthesizerTest, AnElementKeptOnceAndDroppedOnceGivesNothing) {
    rows.push_back(row({3}, {}));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListFilterSynthesizerTest, TheTestIsHandedEachDistinctElementWithWhetherItIsKept) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& test_signature, const std::vector<example>& tests) {
            EXPECT_EQ(test_signature.parameter_types, std::vector<const type*>{&integer_type});
            EXPECT_EQ(test_signature.return_type, &boolean_type);
            EXPECT_EQ(tests.size(), 6u);
            for (const example& test : tests)
                EXPECT_EQ(std::any_cast<bool>(test.output), std::any_cast<const integer&>(test.inputs[0]) > 0);
            return std::vector<definition_t>{};
        });
    sut.synthesize(signature, rows);
}

TEST_F(ListFilterSynthesizerTest, ATestThatFiltersEveryRowIsWrittenAsAFilterOfTheList) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_test("positive", 0)}));
    EXPECT_CALL(make_definition, make_definition("filtered", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "positive");
}

TEST_F(ListFilterSynthesizerTest, ATestThatMisfiltersARowIsSkipped) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_test("above_two", 2), make_test("positive", 0)}));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "positive");
}

TEST_F(ListFilterSynthesizerTest, WithNoCandidateTheTestIsTheTableOfTheElements) {
    const definition_t table = make_test("table", 0);
    EXPECT_CALL(synthesize_lookup, synthesize(_, _)).WillOnce(Return(table));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "table");
}

TEST_F(ListFilterSynthesizerTest, NoTestThatFiltersEveryRowGivesNothing) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_test("above_two", 2)}));
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
