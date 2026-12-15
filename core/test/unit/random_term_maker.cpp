#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/random_term_maker.hpp"

namespace {

using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;
using ::testing::StrictMock;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockGetDefinitions {
    MOCK_METHOD(const definitions_t&, get_definitions, (), (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The vocabulary, in order: `not` (one bit), `zero` (a constant), `and` (two bits), `one` (a constant). So the
// constants are `zero`, `one` and the operators `not`, `and`. The children chance is 500. Every test proves the exact
// draws made, in order.
struct RandomTermMakerTest : public ::testing::Test {
    NiceMock<MockGetDefinitions> get_definitions;
    StrictMock<MockDraw> draw;

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> zero = std::make_shared<const function_definition>(
        function_definition{.name = "zero", .parameter_count = 0, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> one = std::make_shared<const function_definition>(
        function_definition{.name = "one", .parameter_count = 0, .callable = {}, .expression = nullptr});
    definitions_t vocabulary{not_definition, zero, and_definition, one};
    definitions_t constants_only{zero, one};
    definitions_t empty{};

    void SetUp() override {
        ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(vocabulary));
    }

    random_term_maker<NiceMock<MockGetDefinitions>, StrictMock<MockDraw>> make_sut(size_t max_depth) {
        return random_term_maker<NiceMock<MockGetDefinitions>, StrictMock<MockDraw>>{get_definitions, draw, 500,
                                                                                     max_depth};
    }

    static size_t param_index(const term& made) {
        return std::get<term::param>(made.content).index;
    }
    static const term::call& call_of(const term& made) {
        return std::get<term::call>(made.content);
    }
};

}

TEST_F(RandomTermMakerTest, AtTheDeepestLevelOnlyALeafIsMadeWithoutDrawingAnOperator) {
    auto sut = make_sut(0);
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(1));
    EXPECT_EQ(param_index(sut.make_term(3)), 1u);
}

TEST_F(RandomTermMakerTest, AnOperatorNotCalledLeavesALeafDrawnUnderTheParameterCountThatParam) {
    auto sut = make_sut(4);
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(2));
    EXPECT_EQ(param_index(sut.make_term(3)), 2u);
}

TEST_F(RandomTermMakerTest, ALeafDrawnAtOrPastTheParameterCountIsTheConstantInVocabularyOrder) {
    auto sut = make_sut(4);
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(3));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(1999));
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(4));
    const term first = sut.make_term(3);
    EXPECT_EQ(call_of(first).definition, zero);
    EXPECT_TRUE(call_of(first).children.empty());
    const term second = sut.make_term(3);
    EXPECT_EQ(call_of(second).definition, one);
    EXPECT_TRUE(call_of(second).children.empty());
}

TEST_F(RandomTermMakerTest, AVocabularyOfConstantsOnlyMakesALeafWithoutDrawingAnOperator) {
    ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(constants_only));
    auto sut = make_sut(4);
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(2));
    EXPECT_EQ(call_of(sut.make_term(1)).definition, one);
}

TEST_F(RandomTermMakerTest, AnEmptyVocabularyMakesOnlyParams) {
    ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(empty));
    auto sut = make_sut(4);
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_EQ(param_index(sut.make_term(2)), 1u);
}

TEST_F(RandomTermMakerTest, TheCallChanceIsDrawnOutOfAThousandPerBitTheOperatorTakes) {
    // The children chance is 500: `not` is called below 500 of 1000, `and` below 500 of 2000.
    auto sut = make_sut(4);
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(500));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(500));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(1));
    EXPECT_EQ(param_index(sut.make_term(2)), 0u);
    EXPECT_EQ(param_index(sut.make_term(2)), 1u);
}

TEST_F(RandomTermMakerTest, ACallIsOfTheOperatorDrawnInVocabularyOrderWithAChildPerParameter) {
    auto sut = make_sut(4);
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(499));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(1999));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(3));
    const term made = sut.make_term(2);
    ASSERT_EQ(call_of(made).definition, and_definition);
    ASSERT_EQ(call_of(made).children.size(), 2u);
    EXPECT_EQ(param_index(call_of(made).children[0]), 0u);
    EXPECT_EQ(call_of(call_of(made).children[1]).definition, one);
}

TEST_F(RandomTermMakerTest, ChildrenAtTheDeepestLevelAreLeaves) {
    auto sut = make_sut(1);
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(0));
    const term made = sut.make_term(1);
    ASSERT_EQ(call_of(made).definition, not_definition);
    ASSERT_EQ(call_of(made).children.size(), 1u);
    EXPECT_EQ(param_index(call_of(made).children[0]), 0u);
}

TEST_F(RandomTermMakerTest, ATermIsGrownDownToTheMaximumDepthAndNoFurther) {
    auto sut = make_sut(2);
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(1));
    const term made = sut.make_term(1);
    const term& middle = call_of(made).children.at(0);
    EXPECT_EQ(call_of(made).definition, not_definition);
    EXPECT_EQ(call_of(middle).definition, not_definition);
    EXPECT_EQ(call_of(call_of(middle).children.at(0)).definition, zero);
}

TEST_F(RandomTermMakerTest, ANoBitSignatureWithNoConstantIsRefused) {
    ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(empty));
    auto sut = make_sut(4);
    EXPECT_THROW(sut.make_term(0), std::logic_error);
}
