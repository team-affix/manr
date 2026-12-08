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
#include "synthesizers/list_map_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::SaveArg;

using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockCollectCandidates {
    MOCK_METHOD(candidates_t, collect_candidates, (const function_signature&, const std::vector<example>&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature (integer, list) → list. The collector answers with candidates of 3, 1 and 2 nodes by default; the term
// writer keeps the term it is handed.
struct ListMapSynthesizerTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type list_type{.content = std::type_index(typeid(integer_list))};
    std::shared_ptr<const function_definition> map = make_sized("map", 0);
    list_map_synthesizer<NiceMock<MockCollectCandidates>, NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>> sut{
        collect_candidates, write_term, make_definition, &integer_type, &list_type, map};

    function_signature signature{.parameter_types = {&integer_type, &list_type}, .return_type = &list_type};
    std::vector<example> rows{
        example{.inputs = {std::any(integer(0)), std::any(integer_list{integer(1), integer(2)})},
                .output = std::any(integer_list{integer(10), integer(20)})},
        example{.inputs = {std::any(integer(0)), std::any(integer_list{integer(3)})},
                .output = std::any(integer_list{integer(30)})}};
    std::shared_ptr<const function_definition> large = make_sized("large", 3);
    std::shared_ptr<const function_definition> small = make_sized("small", 1);
    std::shared_ptr<const function_definition> medium = make_sized("medium", 2);
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_sized("mapped", 0);
    term handed{.content = term::param{.index = 99}};

    void SetUp() override {
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{large, small, medium}));
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& written_term) {
            handed = written_term;
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    // A definition whose expression has the given number of param nodes.
    static std::shared_ptr<const function_definition> make_sized(std::string name, size_t node_count) {
        std::shared_ptr<expression> sized =
            std::make_shared<expression>(::expression{.parameter_types = {}, .root = 0, .nodes = {}});
        for (size_t index = 0; index < node_count; ++index)
            sized->nodes.emplace(index, node{.content = node::param{.index = 0}});
        return std::make_shared<const function_definition>(
            function_definition{.name = std::move(name), .function_type = nullptr, .callable = {}, .expression = sized});
    }
    std::shared_ptr<const function_definition> mapped_function() const {
        const term::call& mapped = std::get<term::call>(handed.content);
        return std::get<term::reference>(mapped.children[0].content).definition;
    }
};

}

TEST_F(ListMapSynthesizerTest, CollectsCandidatesForOneIntegerToIntegerFunction) {
    function_signature asked{.parameter_types = {}, .return_type = nullptr};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce(::testing::DoAll(SaveArg<0>(&asked), Return(candidates_t{small})));
    sut.synthesize(signature, rows);
    EXPECT_EQ(asked, (function_signature{.parameter_types = {&integer_type}, .return_type = &integer_type}));
}

TEST_F(ListMapSynthesizerTest, CollectsOneRowPerElementPairAcrossRowsInOrder) {
    std::vector<example> elements;
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce(::testing::DoAll(SaveArg<1>(&elements), Return(candidates_t{small})));
    sut.synthesize(signature, rows);
    ASSERT_EQ(elements.size(), 3u);
    const int expected_inputs[] = {1, 2, 3};
    for (size_t index = 0; index < 3; ++index) {
        ASSERT_EQ(elements[index].inputs.size(), 1u);
        EXPECT_EQ(std::any_cast<integer>(elements[index].inputs[0]), integer(expected_inputs[index]));
        EXPECT_EQ(std::any_cast<integer>(elements[index].output), integer(expected_inputs[index] * 10));
    }
}

TEST_F(ListMapSynthesizerTest, MapsTheSmallestCandidateOverTheListInput) {
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    const term::call& mapped = std::get<term::call>(handed.content);
    EXPECT_EQ(mapped.definition, map);
    ASSERT_EQ(mapped.children.size(), 2u);
    EXPECT_EQ(std::get<term::reference>(mapped.children[0].content).definition, small);
    EXPECT_EQ(std::get<term::param>(mapped.children[1].content).index, 1u);
}

TEST_F(ListMapSynthesizerTest, AmongEquallySmallCandidatesTheFirstIsKept) {
    const std::shared_ptr<const function_definition> other_small = make_sized("other_small", 1);
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(candidates_t{medium, other_small, small}));
    sut.synthesize(signature, rows);
    EXPECT_EQ(mapped_function(), other_small);
}

TEST_F(ListMapSynthesizerTest, MakesTheMappedDefinitionOverTheSignaturesParameters) {
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("mapped", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(ListMapSynthesizerTest, NoCandidateGivesNothing) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{}));
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListMapSynthesizerTest, AnInputListOfAnotherLengthThanItsOutputSkipsTheInput) {
    rows[1].output = std::any(integer_list{integer(30), integer(40)});
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListMapSynthesizerTest, AMisalignedListInputGivesWayToALaterAlignedOne) {
    const function_signature two_lists{.parameter_types = {&list_type, &list_type}, .return_type = &list_type};
    const std::vector<example> two_list_rows{
        example{.inputs = {std::any(integer_list{integer(1)}), std::any(integer_list{integer(2), integer(3)})},
                .output = std::any(integer_list{integer(20), integer(30)})}};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(1);
    EXPECT_EQ(sut.synthesize(two_lists, two_list_rows), made);
    EXPECT_EQ(std::get<term::param>(std::get<term::call>(handed.content).children[1].content).index, 1u);
}

TEST_F(ListMapSynthesizerTest, AListInputWithNoCandidateGivesWayToALaterOne) {
    const function_signature two_lists{.parameter_types = {&list_type, &list_type}, .return_type = &list_type};
    const std::vector<example> two_list_rows{
        example{.inputs = {std::any(integer_list{integer(1)}), std::any(integer_list{integer(2)})},
                .output = std::any(integer_list{integer(20)})}};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce(Return(candidates_t{}))
        .WillOnce(Return(candidates_t{small}));
    EXPECT_EQ(sut.synthesize(two_lists, two_list_rows), made);
    EXPECT_EQ(std::get<term::param>(std::get<term::call>(handed.content).children[1].content).index, 1u);
}

TEST_F(ListMapSynthesizerTest, OnlyEmptyListsGiveNothingWithoutCollecting) {
    const std::vector<example> empty_rows{
        example{.inputs = {std::any(integer(0)), std::any(integer_list{})}, .output = std::any(integer_list{})}};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, empty_rows), nullptr);
}

TEST_F(ListMapSynthesizerTest, ANonListReturnTypeGivesNothingWithoutCollecting) {
    const function_signature integer_signature{.parameter_types = {&list_type}, .return_type = &integer_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(integer_signature, {}), nullptr);
}

TEST_F(ListMapSynthesizerTest, NoListInputGivesNothingWithoutCollecting) {
    const function_signature integer_input{.parameter_types = {&integer_type}, .return_type = &list_type};
    const std::vector<example> integer_rows{
        example{.inputs = {std::any(integer(1))}, .output = std::any(integer_list{integer(1)})}};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(integer_input, integer_rows), nullptr);
}
