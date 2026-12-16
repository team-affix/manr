#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/column_transposer.hpp"

namespace {

// Four rows of three inputs held by column, no two rows alike and no two columns alike, and `examples` their rows: the
// same pair the example transposer's test turns the other way.
struct ColumnTransposerTest : public ::testing::Test {
    column_transposer sut;

    example_columns transposed{
        .inputs = columns{.row_count = 4,
                          .bits = {{true, false, true, false}, {false, true, true, false}, {false, false, true, true}}},
        .output = {false, true, true, false}};
    std::vector<example> examples{example{.inputs = {true, false, false}, .output = false},
                                  example{.inputs = {false, true, false}, .output = true},
                                  example{.inputs = {true, true, true}, .output = true},
                                  example{.inputs = {false, false, true}, .output = false}};
};

}

TEST_F(ColumnTransposerTest, NoRowsGiveNoExamples) {
    EXPECT_TRUE(sut.transpose_columns(example_columns{.inputs = columns{.row_count = 0, .bits = {}}, .output = {}})
                    .empty());
}

TEST_F(ColumnTransposerTest, NoRowsOfSomeInputsGiveNoExamples) {
    EXPECT_TRUE(
        sut.transpose_columns(example_columns{.inputs = columns{.row_count = 0, .bits = {{}, {}}}, .output = {}})
            .empty());
}

TEST_F(ColumnTransposerTest, OneRowGivesOneExampleOfThatRowsBits) {
    const example_columns one{.inputs = columns{.row_count = 1, .bits = {{false}, {true}}}, .output = {true}};
    EXPECT_EQ(sut.transpose_columns(one), (std::vector<example>{example{.inputs = {false, true}, .output = true}}));
}

TEST_F(ColumnTransposerTest, ManyRowsGiveOneExamplePerRowInOrder) {
    EXPECT_EQ(sut.transpose_columns(transposed), examples);
}

TEST_F(ColumnTransposerTest, ReorderingTheRowsOfEveryColumnReordersTheExamples) {
    const example_columns reversed{.inputs = columns{.row_count = 4,
                                                     .bits = {{false, true, false, true},
                                                              {false, true, true, false},
                                                              {true, true, false, false}}},
                                   .output = {false, true, true, false}};
    EXPECT_EQ(sut.transpose_columns(reversed), (std::vector<example>{examples[3], examples[2], examples[1],
                                                                     examples[0]}));
}

TEST_F(ColumnTransposerTest, RowsWithNoInputsStillGiveOneExampleEach) {
    const example_columns constant{.inputs = columns{.row_count = 3, .bits = {}}, .output = {true, false, false}};
    EXPECT_EQ(sut.transpose_columns(constant),
              (std::vector<example>{example{.inputs = {}, .output = true}, example{.inputs = {}, .output = false},
                                    example{.inputs = {}, .output = false}}));
}

TEST_F(ColumnTransposerTest, ManyInputsEachGiveTheirPlaceInEveryExample) {
    const example_columns wide{
        .inputs = columns{.row_count = 2,
                          .bits = {{true, false}, {false, false}, {false, false}, {false, true}, {false, false},
                                   {false, false}, {false, false}, {true, false}}},
        .output = {true, false}};
    EXPECT_EQ(sut.transpose_columns(wide),
              (std::vector<example>{
                  example{.inputs = {true, false, false, false, false, false, false, true}, .output = true},
                  example{.inputs = {false, false, false, true, false, false, false, false}, .output = false}}));
}

TEST_F(ColumnTransposerTest, AnOutputOfTheWrongLengthThrowsInDebug) {
    const example_columns ragged{.inputs = columns{.row_count = 2, .bits = {{true, false}}}, .output = {true}};
    EXPECT_THROW(sut.transpose_columns(ragged), std::logic_error);
}

TEST_F(ColumnTransposerTest, AnInputColumnOfTheWrongLengthThrowsInDebug) {
    const example_columns ragged{.inputs = columns{.row_count = 2, .bits = {{true, false}, {true}}},
                                 .output = {true, false}};
    EXPECT_THROW(sut.transpose_columns(ragged), std::logic_error);
}
