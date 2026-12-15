#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/candidate_chooser.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// Candidates of 1, 2 and 3 nodes weigh 720721, 360361 and 240241: 1321323 together.
struct CandidateChooserTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    candidate_chooser<NiceMock<MockDraw>> sut{draw};

    std::shared_ptr<const function_definition> one = make_sized("one", 1);
    std::shared_ptr<const function_definition> two = make_sized("two", 2);
    std::shared_ptr<const function_definition> three = make_sized("three", 3);
    definitions_t candidates{one, two, three};

    static std::shared_ptr<const function_definition> make_sized(std::string name, size_t size) {
        std::shared_ptr<expression> syntax =
            std::make_shared<expression>(expression{.parameter_count = 1, .roots = {0}, .nodes = {}});
        for (size_t id = 0; id < size; ++id)
            syntax->nodes.emplace(id, node{.content = node::param{.index = 0}});
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .parameter_count = 1, .callable = {}, .expression = syntax});
    }
};

}

TEST_F(CandidateChooserTest, TheDrawIsOutOfTheTotalWeight) {
    EXPECT_CALL(draw, draw(720721 + 360361 + 240241)).WillOnce(Return(0));
    sut.choose_candidate(candidates);
}

TEST_F(CandidateChooserTest, ASingleCandidateIsDrawnOutOfItsOwnWeightAndChosen) {
    EXPECT_CALL(draw, draw(720720 / 7 + 1)).WillOnce(Return(5));
    EXPECT_EQ(sut.choose_candidate(definitions_t{make_sized("seven", 7)})->name, "seven");
}

TEST_F(CandidateChooserTest, ADrawOfZeroChoosesTheFirst) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_candidate(candidates), one);
}

TEST_F(CandidateChooserTest, TheLastDrawInTheFirstWeightChoosesTheFirst) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(720720));
    EXPECT_EQ(sut.choose_candidate(candidates), one);
}

TEST_F(CandidateChooserTest, TheFirstDrawPastTheFirstWeightChoosesTheSecond) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(720721));
    EXPECT_EQ(sut.choose_candidate(candidates), two);
}

TEST_F(CandidateChooserTest, TheLastDrawInTheSecondWeightChoosesTheSecond) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(720721 + 360360));
    EXPECT_EQ(sut.choose_candidate(candidates), two);
}

TEST_F(CandidateChooserTest, TheFirstDrawPastTheSecondWeightChoosesTheThird) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(720721 + 360361));
    EXPECT_EQ(sut.choose_candidate(candidates), three);
}

TEST_F(CandidateChooserTest, TheLastDrawChoosesTheLast) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(720721 + 360361 + 240240));
    EXPECT_EQ(sut.choose_candidate(candidates), three);
}

TEST_F(CandidateChooserTest, ASizeOneCandidateIsAboutNTimesLikelierThanASizeNOne) {
    // Size 1 weighs 720721 and size 12 weighs 60061: the draws choosing each, out of 780782, are about 12 to 1.
    std::shared_ptr<const function_definition> small = make_sized("small", 1);
    std::shared_ptr<const function_definition> large = make_sized("large", 12);
    const definitions_t pair{small, large};
    const size_t small_draws = 720721;
    const size_t large_draws = 60061;
    EXPECT_CALL(draw, draw(small_draws + large_draws))
        .WillOnce(Return(small_draws - 1))
        .WillOnce(Return(small_draws))
        .WillOnce(Return(small_draws + large_draws - 1));
    EXPECT_EQ(sut.choose_candidate(pair), small);
    EXPECT_EQ(sut.choose_candidate(pair), large);
    EXPECT_EQ(sut.choose_candidate(pair), large);
    EXPECT_NEAR(static_cast<double>(small_draws) / static_cast<double>(large_draws), 12.0, 0.01);
}

TEST_F(CandidateChooserTest, EqualSizesAreEquallyLikely) {
    std::shared_ptr<const function_definition> left = make_sized("left", 4);
    std::shared_ptr<const function_definition> right = make_sized("right", 4);
    EXPECT_CALL(draw, draw(2 * (180180 + 1))).WillOnce(Return(180180)).WillOnce(Return(180181));
    EXPECT_EQ(sut.choose_candidate(definitions_t{left, right}), left);
    EXPECT_EQ(sut.choose_candidate(definitions_t{left, right}), right);
}

TEST_F(CandidateChooserTest, AVeryLargeCandidateStillHasAChance) {
    std::shared_ptr<const function_definition> huge = make_sized("huge", 1000000);
    EXPECT_CALL(draw, draw(720721 + 1)).WillOnce(Return(720721));
    EXPECT_EQ(sut.choose_candidate(definitions_t{one, huge}), huge);
}
