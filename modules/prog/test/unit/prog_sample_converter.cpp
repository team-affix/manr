#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_sample_converter.hpp"

using ::testing::InSequence;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

struct MockParse {
    MOCK_METHOD(const expr*, parse, (const std::string&));
};

struct ProgSampleConverterTest : ::testing::Test {
    StrictMock<MockParse> parse;
    prog_sample_converter<MockParse> converter{parse};
    const expr first_input{expr::functor{.id = 101, .args = {}}};
    const expr first_output{expr::functor{.id = 102, .args = {}}};
    const expr second_input{expr::functor{.id = 103, .args = {}}};
    const expr second_output{expr::functor{.id = 104, .args = {}}};
};

}

TEST_F(ProgSampleConverterTest, EachSampleIsParsedInputThenOutputInOrder) {
    InSequence sequence;
    EXPECT_CALL(parse, parse("[1, 2]")).WillOnce(Return(&first_input));
    EXPECT_CALL(parse, parse("3")).WillOnce(Return(&first_output));
    EXPECT_CALL(parse, parse("[]")).WillOnce(Return(&second_input));
    EXPECT_CALL(parse, parse("0")).WillOnce(Return(&second_output));
    EXPECT_EQ(converter.convert({{.input = "[1, 2]", .output = "3"}, {.input = "[]", .output = "0"}}),
              (std::vector<pw_data_point>{{.input = &first_input, .output = &first_output},
                                          {.input = &second_input, .output = &second_output}}));
}

TEST_F(ProgSampleConverterTest, NoSamplesAreNoPoints) {
    EXPECT_TRUE(converter.convert({}).empty());
}
