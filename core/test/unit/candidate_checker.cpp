#include <any>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/candidate_checker.hpp"
#include "value_objects/type.hpp"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

namespace {

struct MockEvaluate {
    MOCK_METHOD(std::any, evaluate, (body_id, const node*, const std::vector<std::any>&));
};

struct MockGetType {
    MOCK_METHOD(const type&, get, (std::type_index), (const));
};

MATCHER_P(HoldsOneInt, expected, "") {
    return arg.size() == 1 && std::any_cast<int>(arg[0]) == expected;
}

struct CandidateCheckerTest : public ::testing::Test {
    MockEvaluate evaluate;
    NiceMock<MockGetType> get_type;
    candidate_checker<MockEvaluate, MockGetType> sut{evaluate, get_type};

    type int_type{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<int>(left) == std::any_cast<int>(right);
        },
        .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value)); },
    };
    node candidate{.content = node::param{.index = 0}};
    data_set squares{
        .input_types = {typeid(int)},
        .output_type = typeid(int),
        .inputs = {{std::any(2)}, {std::any(3)}},
        .outputs = {std::any(4), std::any(9)},
    };

    void SetUp() override {
        ON_CALL(get_type, get(std::type_index(typeid(int)))).WillByDefault(ReturnRef(int_type));
    }
};

}

TEST_F(CandidateCheckerTest, ACandidateThatAgreesOnEveryRowPasses) {
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(2))).WillOnce(Return(std::any(4)));
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(3))).WillOnce(Return(std::any(9)));
    EXPECT_TRUE(sut.check(&candidate, squares));
}

TEST_F(CandidateCheckerTest, ACandidateThatDisagreesOnOneRowFails) {
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(2))).WillOnce(Return(std::any(4)));
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(3))).WillOnce(Return(std::any(6)));
    EXPECT_FALSE(sut.check(&candidate, squares));
}

TEST_F(CandidateCheckerTest, TheCheckStopsAtTheFirstDisagreement) {
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(2))).WillOnce(Return(std::any(5)));
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(3))).Times(0);
    EXPECT_FALSE(sut.check(&candidate, squares));
}

TEST_F(CandidateCheckerTest, AnythingPassesOnNoRows) {
    const data_set unseen{.input_types = {typeid(int)}, .output_type = typeid(int), .inputs = {}, .outputs = {}};
    EXPECT_CALL(evaluate, evaluate(_, _, _)).Times(0);
    EXPECT_TRUE(sut.check(&candidate, unseen));
}

TEST_F(CandidateCheckerTest, OutputsAreComparedByTheOutputTypesEquality) {
    type mod_ten{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<int>(left) % 10 == std::any_cast<int>(right) % 10;
        },
        .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value) % 10); },
    };
    EXPECT_CALL(get_type, get(std::type_index(typeid(int)))).WillOnce(ReturnRef(mod_ten));
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(2))).WillOnce(Return(std::any(14)));
    EXPECT_CALL(evaluate, evaluate(_, &candidate, HoldsOneInt(3))).WillOnce(Return(std::any(19)));
    EXPECT_TRUE(sut.check(&candidate, squares));
}
