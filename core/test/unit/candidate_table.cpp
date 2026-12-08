#include <memory>
#include <string>
#include <gtest/gtest.h>
#include "infrastructure/candidate_table.hpp"

namespace {

struct CandidateTableTest : public ::testing::Test {
    candidate_table sut;
    std::shared_ptr<const function_definition> first = std::make_shared<const function_definition>(
        function_definition{.name = "first", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second = std::make_shared<const function_definition>(
        function_definition{.name = "second", .function_type = nullptr, .callable = {}, .expression = nullptr});
};

}

TEST_F(CandidateTableTest, AKeyNeverInsertedIsNotFound) {
    EXPECT_EQ(sut.find("key"), nullptr);
}

TEST_F(CandidateTableTest, AnInsertedKeyFindsItsCandidates) {
    sut.insert("key", {first, second});
    const candidate_table::candidates_t* const found = sut.find("key");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(*found, (candidate_table::candidates_t{first, second}));
    EXPECT_EQ(sut.find("other"), nullptr);
}

TEST_F(CandidateTableTest, AnEmptyListIsFoundAsEmpty) {
    sut.insert("key", {});
    const candidate_table::candidates_t* const found = sut.find("key");
    ASSERT_NE(found, nullptr);
    EXPECT_TRUE(found->empty());
}

TEST_F(CandidateTableTest, InsertingAKeyAgainReplacesItsCandidates) {
    sut.insert("key", {first});
    sut.insert("key", {second});
    EXPECT_EQ(*sut.find("key"), (candidate_table::candidates_t{second}));
}
