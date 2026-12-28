#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/vocabulary_refresher.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::ReturnRef;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockGetHelpers {
    MOCK_METHOD(const definitions_t&, get_helpers, (), (const));
};
struct MockSetDefinitions {
    MOCK_METHOD(void, set_definitions, (definitions_t));
};

struct VocabularyRefresherTest : public ::testing::Test {
    static std::shared_ptr<const function_definition> make(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 1, .callable = {}, .expression = nullptr});
    }
    NiceMock<MockGetHelpers> get_helpers;
    NiceMock<MockSetDefinitions> set_definitions;
    definitions_t primitives{make("and"), make("not")};
    definitions_t helpers{make("f1")};
    vocabulary_refresher<NiceMock<MockGetHelpers>, NiceMock<MockSetDefinitions>> sut{get_helpers, set_definitions,
                                                                                      primitives};
};

}

TEST_F(VocabularyRefresherTest, TheVocabularyIsThePrimitivesThenTheHelpersTheModelHasNow) {
    EXPECT_CALL(get_helpers, get_helpers()).WillOnce(ReturnRef(helpers));
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{primitives[0], primitives[1], helpers[0]}));
    sut.refresh_vocabulary();
}
