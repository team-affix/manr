#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/vocabulary_store.hpp"

namespace {

struct VocabularyStoreTest : public ::testing::Test {
    vocabulary_store sut;

    std::shared_ptr<const function_definition> first = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 0, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second = std::make_shared<const function_definition>(
        function_definition{.name = "second", .parameter_count = 2, .callable = {}, .expression = nullptr});
};

}

TEST_F(VocabularyStoreTest, ANewStoreHoldsNoDefinition) {
    EXPECT_TRUE(sut.get_definitions().empty());
}

TEST_F(VocabularyStoreTest, TheDefinitionsSetAreGivenBackInOrder) {
    sut.set_definitions({second, first});
    EXPECT_EQ(sut.get_definitions(), (std::vector<std::shared_ptr<const function_definition>>{second, first}));
}

TEST_F(VocabularyStoreTest, SettingDefinitionsReplacesThoseBefore) {
    sut.set_definitions({first, second});
    sut.set_definitions({second});
    EXPECT_EQ(sut.get_definitions(), (std::vector<std::shared_ptr<const function_definition>>{second}));
}

TEST_F(VocabularyStoreTest, SettingNoDefinitionsEmptiesTheStore) {
    sut.set_definitions({first});
    sut.set_definitions({});
    EXPECT_TRUE(sut.get_definitions().empty());
}
