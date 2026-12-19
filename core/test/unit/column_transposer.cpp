#include <cstddef>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/column_transposer.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

// Four rows of three inputs held by column, no two rows alike and no two columns alike, and `examples` their rows: the
// same pair the example transposer's test turns the other way. The bit reader reads each bit for real.
struct ColumnTransposerTest : public ::testing::Test {
    NiceMock<MockReadBit> read_bit;
    column_transposer<NiceMock<MockReadBit>> sut{read_bit};

    example_columns transposed{
        .inputs = columns{.row_count = 4,
                          .bits = {bit_column::pack({true, false, true, false}),
                                   bit_column::pack({false, true, true, false}),
                                   bit_column::pack({false, false, true, true})}},
        .output = bit_column::pack({false, true, true, false})};
    std::vector<example> examples{example{.inputs = {true, false, false}, .output = false},
                                  example{.inputs = {false, true, false}, .output = true},
                                  example{.inputs = {true, true, true}, .output = true},
                                  example{.inputs = {false, false, true}, .output = false}};

    ColumnTransposerTest() {
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
        });
    }
};

}

TEST_F(ColumnTransposerTest, NoRowsGiveNoExamples) {
    EXPECT_TRUE(sut.transpose_columns(example_columns{.inputs = columns{.row_count = 0, .bits = {}}, .output = {}})
                    .empty());
}

TEST_F(ColumnTransposerTest, NoRowsOfSomeInputsGiveNoExamples) {
    const example_columns none{
        .inputs = columns{.row_count = 0, .bits = {bit_column::pack({}), bit_column::pack({})}}, .output = {}};
    EXPECT_TRUE(sut.transpose_columns(none).empty());
}

TEST_F(ColumnTransposerTest, OneRowGivesOneExampleOfThatRowsBits) {
    const example_columns one{
        .inputs = columns{.row_count = 1, .bits = {bit_column::pack({false}), bit_column::pack({true})}},
        .output = bit_column::pack({true})};
    EXPECT_EQ(sut.transpose_columns(one), (std::vector<example>{example{.inputs = {false, true}, .output = true}}));
}

TEST_F(ColumnTransposerTest, ManyRowsGiveOneExamplePerRowInOrder) {
    EXPECT_EQ(sut.transpose_columns(transposed), examples);
}

TEST_F(ColumnTransposerTest, ReorderingTheRowsOfEveryColumnReordersTheExamples) {
    const example_columns reversed{.inputs = columns{.row_count = 4,
                                                     .bits = {bit_column::pack({false, true, false, true}),
                                                              bit_column::pack({false, true, true, false}),
                                                              bit_column::pack({true, true, false, false})}},
                                   .output = bit_column::pack({false, true, true, false})};
    EXPECT_EQ(sut.transpose_columns(reversed), (std::vector<example>{examples[3], examples[2], examples[1],
                                                                     examples[0]}));
}

TEST_F(ColumnTransposerTest, RowsWithNoInputsStillGiveOneExampleEach) {
    const example_columns constant{.inputs = columns{.row_count = 3, .bits = {}},
                                   .output = bit_column::pack({true, false, false})};
    EXPECT_EQ(sut.transpose_columns(constant),
              (std::vector<example>{example{.inputs = {}, .output = true}, example{.inputs = {}, .output = false},
                                    example{.inputs = {}, .output = false}}));
}

TEST_F(ColumnTransposerTest, ManyInputsEachGiveTheirPlaceInEveryExample) {
    const example_columns wide{
        .inputs = columns{.row_count = 2,
                          .bits = {bit_column::pack({true, false}), bit_column::pack({false, false}),
                                   bit_column::pack({false, false}), bit_column::pack({false, true}),
                                   bit_column::pack({false, false}), bit_column::pack({false, false}),
                                   bit_column::pack({false, false}), bit_column::pack({true, false})}},
        .output = bit_column::pack({true, false})};
    EXPECT_EQ(sut.transpose_columns(wide),
              (std::vector<example>{
                  example{.inputs = {true, false, false, false, false, false, false, true}, .output = true},
                  example{.inputs = {false, false, false, true, false, false, false, false}, .output = false}}));
}

TEST_F(ColumnTransposerTest, AnOutputOfTheWrongLengthThrowsInDebug) {
    const example_columns ragged{.inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false})}},
                                 .output = bit_column::pack({true})};
    EXPECT_THROW(sut.transpose_columns(ragged), std::logic_error);
}

TEST_F(ColumnTransposerTest, AnInputColumnOfTheWrongLengthThrowsInDebug) {
    const example_columns ragged{
        .inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false}), bit_column::pack({true})}},
        .output = bit_column::pack({true, false})};
    EXPECT_THROW(sut.transpose_columns(ragged), std::logic_error);
}
