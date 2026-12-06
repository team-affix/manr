#include <memory>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/function_definition_releaser.hpp"

namespace {

struct MockEraseBody {
    MOCK_METHOD(void, erase, (const function_definition*));
};

struct FunctionDefinitionReleaserTest : public ::testing::Test {
    MockEraseBody erase_body;
    function_definition_releaser<MockEraseBody> sut{.erase_body_ = &erase_body};
};

}

TEST_F(FunctionDefinitionReleaserTest, ItErasesTheDefinitionFromTheTableAndFreesIt) {
    const function_definition* released = new function_definition{.name = "f", .function_type = nullptr,
                                                                  .callable = {}};
    EXPECT_CALL(erase_body, erase(released)).Times(1);
    sut(released);
}

TEST_F(FunctionDefinitionReleaserTest, ASharedDefinitionIsErasedWhenItsLastHolderGoes) {
    std::shared_ptr<const function_definition> held(
        new function_definition{.name = "f", .function_type = nullptr, .callable = {}}, sut);
    std::shared_ptr<const function_definition> also_held = held;
    EXPECT_CALL(erase_body, erase(held.get())).Times(0);
    held.reset();
    ::testing::Mock::VerifyAndClearExpectations(&erase_body);
    EXPECT_CALL(erase_body, erase(also_held.get())).Times(1);
    also_held.reset();
}
