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
#include "synthesizers/default_piecewise_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;
using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(candidates_t, collect_candidates, (const function_signature&, const std::vector<example>&), (const));
};
struct MockFindSplits {
    MOCK_METHOD(bank_t, find_splits, (const bank_t&), (const));
};
struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockReadTerm {
    MOCK_METHOD(term, read_term, (const expression&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature int → int over the inputs 1, 2, 3, 4. Conditions are bools, taken when true; other values are ints. The
// choice is `if`, of type (bool, int, int) → int. Banked terms are named calls with no children; the leaf synthesizers
// give nothing unless a test says so. The term writer keeps the term it is handed, printed by names.
struct DefaultPiecewiseSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockFindSplits> find_splits;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockReadTerm> read_term;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type if_type{.content = function_signature{.parameter_types = {&bool_type, &int_type, &int_type},
                                               .return_type = &int_type}};
    type wrong_type{.content = function_signature{.parameter_types = {&int_type, &int_type, &int_type},
                                                  .return_type = &int_type}};
    std::shared_ptr<const function_definition> choice = make_typed("if", &if_type);
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    bank_t bank;
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_typed("piecewise", nullptr);
    std::string handed;

    using sut_t = default_piecewise_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockCollectCandidates>,
                                        NiceMock<MockFindSplits>, NiceMock<MockCompareValues>, NiceMock<MockReadTerm>,
                                        NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(find_splits, find_splits(_)).WillByDefault(Return(bank_t{}));
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{}));
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([this](const type* compared, const std::any& left, const std::any& right) {
                if (compared == &bool_type) return std::any_cast<bool>(left) == std::any_cast<bool>(right);
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            handed = print_term(built);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    sut_t make_sut(candidates_t choices, size_t max_depth) {
        return make_limited_sut(std::move(choices), max_depth, 6, 3);
    }
    sut_t make_limited_sut(candidates_t choices, size_t max_depth, size_t max_branches, size_t max_cover_size) {
        return sut_t{enumerate_terms, collect_candidates, find_splits,       compare_values, read_term,
                     write_term,      make_definition,    &bool_type,        std::any(true), std::move(choices),
                     max_depth,       max_branches,       max_cover_size};
    }
    static std::shared_ptr<const function_definition> make_typed(std::string name, const type* function_type) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = {}, .expression = nullptr});
    }
    static default_banked_term make_banked(std::string name, const type* value_type, std::vector<std::any> values,
                                   size_t size) {
        return default_banked_term{
            .built = term{.content = term::call{.definition = make_typed(std::move(name), nullptr), .children = {}}},
            .value_type = value_type,
            .values = std::move(values),
            .size = size};
    }
    default_banked_term make_constant(std::string name, int value, size_t row_count) const {
        return make_banked(std::move(name), &int_type, std::vector<std::any>(row_count, std::any(value)), 1);
    }
    default_banked_term make_condition(std::string name, std::vector<bool> taken, size_t size) const {
        std::vector<std::any> values;
        for (const bool row : taken)
            values.push_back(std::any(row));
        return make_banked(std::move(name), &bool_type, std::move(values), size);
    }
    static std::vector<example> make_rows(std::vector<int> outputs) {
        std::vector<example> rows;
        for (size_t row = 0; row < outputs.size(); ++row)
            rows.push_back(example{.inputs = {std::any(int(row + 1))}, .output = std::any(outputs[row])});
        return rows;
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

TEST_F(DefaultPiecewiseSynthesizerTest, FewerThanTwoRowsGiveNothing) {
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10})), nullptr);
}

TEST_F(DefaultPiecewiseSynthesizerTest, NoChoiceOfTheConditionalsTypeGivesNothing) {
    const sut_t sut = make_sut({make_typed("wrong", &wrong_type)}, 3);
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), nullptr);
}

TEST_F(DefaultPiecewiseSynthesizerTest, RowsOneLeafFitsGiveNothing) {
    bank = {make_constant("ten", 10, 4), make_condition("small", {true, true, false, false}, 3)};
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 10, 10})), nullptr);
}

TEST_F(DefaultPiecewiseSynthesizerTest, AConditionSplitsTheRowsAndEachSideIsFittedOnItsOwn) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4),
            make_condition("small", {true, true, false, false}, 3)};
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("piecewise", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), made);
    EXPECT_EQ(handed, "if(small,ten,twenty)");
}

TEST_F(DefaultPiecewiseSynthesizerTest, TheFirstBranchTakesTheRowsWhereTheConditionGivesTheChosenValue) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4),
            make_condition("large", {false, false, true, true}, 3)};
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), made);
    EXPECT_EQ(handed, "if(large,twenty,ten)");
}

TEST_F(DefaultPiecewiseSynthesizerTest, TheSplitFindersConditionsOverTheBankAreUsed) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4)};
    const shared_bank_t enumerated = std::make_shared<const bank_t>(bank);
    ON_CALL(enumerate_terms, enumerate_terms(_, _)).WillByDefault(Return(enumerated));
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_CALL(find_splits, find_splits(_)).WillOnce([this, enumerated](const bank_t& searched) {
        EXPECT_EQ(&searched, enumerated.get());
        return bank_t{make_condition("found", {true, true, false, false}, 3)};
    });
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), made);
    EXPECT_EQ(handed, "if(found,ten,twenty)");
}

TEST_F(DefaultPiecewiseSynthesizerTest, OfConditionsThatSplitTheRowsAlikeTheSmallerIsUsed) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4),
            make_condition("big", {true, true, false, false}, 5),
            make_condition("opposite", {false, false, true, true}, 2)};
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), made);
    EXPECT_EQ(handed, "if(opposite,twenty,ten)");
}

TEST_F(DefaultPiecewiseSynthesizerTest, ASideIsFittedByALeafSynthesizersCandidateOnItsRowsAlone) {
    bank = {make_constant("ten", 10, 4), make_condition("small", {true, true, false, false}, 3)};
    const std::shared_ptr<expression> twenty_syntax = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {{0, node{.content = node::param{.index = 0}}}}});
    const std::shared_ptr<const function_definition> twenty = std::make_shared<const function_definition>(
        function_definition{.name = "twenty", .function_type = nullptr, .callable = {}, .expression = twenty_syntax});
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault([twenty](const function_signature&, const std::vector<example>& masked) {
            for (const example& row : masked)
                if (std::any_cast<int>(row.output) != 20) return candidates_t{};
            return candidates_t{twenty};
        });
    EXPECT_CALL(read_term, read_term(_)).WillRepeatedly([](const expression&) {
        return term{.content = term::reference{.definition = make_typed("leaf", nullptr)}};
    });
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), made);
    EXPECT_EQ(handed, "if(small,ten,&leaf)");
}

// Both conditions leave one side fitted; `second` fits two rows that way and `first` one, so `second` is followed
// first, and the equal-sized conditional through `first` does not replace it.
TEST_F(DefaultPiecewiseSynthesizerTest, ASideNoLeafFitsIsSplitAgain) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4), make_constant("thirty", 30, 4),
            make_condition("first", {true, false, false, false}, 3),
            make_condition("second", {true, true, false, false}, 3)};
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 20, 30, 30})), made);
    EXPECT_EQ(handed, "if(second,if(first,ten,twenty),thirty)");
}

TEST_F(DefaultPiecewiseSynthesizerTest, NoSplitDeeperThanTheMaxDepthIsTried) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4), make_constant("thirty", 30, 4),
            make_condition("first", {true, false, false, false}, 3),
            make_condition("second", {true, true, false, false}, 3)};
    const sut_t sut = make_sut({choice}, 1);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 20, 30, 30})), nullptr);
}

TEST_F(DefaultPiecewiseSynthesizerTest, NoConditionThatSplitsTheRowsGivesNothing) {
    bank = {make_constant("ten", 10, 4), make_constant("twenty", 20, 4),
            make_condition("always", {true, true, true, true}, 1)};
    const sut_t sut = make_sut({choice}, 3);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 20})), nullptr);
}

// Rows 1 … 6 give 10, 10, 20, 30, 30, 40, and no condition leaves a side fitted. `wide` leaves sides a constant covers
// two rows of each, `inner` three in all and `alternate` two; `inner` then splits each side of `wide` into leaves. With
// one branch followed, `wide` is followed only when sides are scored by how far small terms cover them.
struct PiecewiseCoverTest : public DefaultPiecewiseSynthesizerTest {
    void SetUp() override {
        DefaultPiecewiseSynthesizerTest::SetUp();
        bank = {make_constant("ten", 10, 6),
                make_constant("twenty", 20, 6),
                make_constant("thirty", 30, 6),
                make_constant("forty", 40, 6),
                make_condition("alternate", {true, false, true, false, true, false}, 3),
                make_condition("inner", {true, true, false, true, true, false}, 3),
                make_condition("wide", {true, true, true, false, false, false}, 3)};
    }
};

TEST_F(PiecewiseCoverTest, TheUnsolvedSplitWhoseSidesSmallTermsCoverBestIsFollowedFirst) {
    const sut_t sut = make_limited_sut({choice}, 2, 1, 3);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 30, 30, 40})), made);
    EXPECT_EQ(handed, "if(wide,if(inner,ten,twenty),if(inner,thirty,forty))");
}

TEST_F(PiecewiseCoverTest, NoTermLargerThanTheMaxCoverSizeScoresASide) {
    const sut_t sut = make_limited_sut({choice}, 2, 1, 0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({10, 10, 20, 30, 30, 40})), nullptr);
}
