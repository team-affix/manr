#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/synthesizer_eraser.hpp"

namespace {

using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockSynthesize {
    MOCK_METHOD(definitions_t, synthesize,
                (const function_signature&, const std::vector<example>&));
};

struct SynthesizerEraserTest : public ::testing::Test {
    StrictMock<MockSynthesize> synthesizer;
    synthesizer_eraser<StrictMock<MockSynthesize>> sut;

    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "made", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> other = std::make_shared<const function_definition>(
        function_definition{.name = "other", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::vector<example> rows{example{.inputs = {true}, .output = false},
                              example{.inputs = {false}, .output = true}};
};

}

TEST_F(SynthesizerEraserTest, TheErasedSynthesizerIsHeldByAddress) {
    const registered_synthesizer erased = sut.erase_synthesizer(synthesizer);
    EXPECT_EQ(erased.synthesizer, static_cast<void*>(&synthesizer));
}

TEST_F(SynthesizerEraserTest, TheRegisteredFunctionCallsTheOriginalsSynthesizeAndReturnsItsDefinitions) {
    const registered_synthesizer erased = sut.erase_synthesizer(synthesizer);
    EXPECT_CALL(synthesizer, synthesize(function_signature{.parameter_count = 1}, Eq(rows)))
        .WillOnce(Return(definitions_t{made, other}));
    EXPECT_EQ(erased.synthesize(erased.synthesizer, function_signature{.parameter_count = 1}, rows),
              (definitions_t{made, other}));
}

TEST_F(SynthesizerEraserTest, TheRegisteredFunctionPassesOnWhenTheOriginalProposesNothing) {
    const registered_synthesizer erased = sut.erase_synthesizer(synthesizer);
    EXPECT_CALL(synthesizer, synthesize(function_signature{.parameter_count = 1}, Eq(rows)))
        .WillOnce(Return(definitions_t{}));
    EXPECT_TRUE(erased.synthesize(erased.synthesizer, function_signature{.parameter_count = 1}, rows).empty());
}

TEST_F(SynthesizerEraserTest, TwoSynthesizersOfOneTypeAreErasedToTheSameFunctionAndCallTheirOwn) {
    NiceMock<MockSynthesize> first;
    NiceMock<MockSynthesize> second;
    synthesizer_eraser<NiceMock<MockSynthesize>> eraser;
    const registered_synthesizer first_erased = eraser.erase_synthesizer(first);
    const registered_synthesizer second_erased = eraser.erase_synthesizer(second);
    EXPECT_EQ(first_erased.synthesize, second_erased.synthesize);
    EXPECT_CALL(first, synthesize).Times(0);
    EXPECT_CALL(second, synthesize).WillOnce(Return(definitions_t{made}));
    EXPECT_EQ(second_erased.synthesize(second_erased.synthesizer, function_signature{.parameter_count = 1}, rows),
              (definitions_t{made}));
}
