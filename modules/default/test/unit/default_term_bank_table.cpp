#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/default_term_bank_table.hpp"
#include "value_objects/type.hpp"

namespace {

using bank_t = std::vector<default_banked_term>;

struct DefaultTermBankTableTest : public ::testing::Test {
    default_term_bank_table sut;
    type int_type{.content = std::type_index(typeid(int))};
    default_banked_term first{.built = term{.content = term::param{.index = 0}},
                      .value_type = &int_type,
                      .values = {std::any(1)},
                      .size = 1};
    default_banked_term second{.built = term{.content = term::param{.index = 1}},
                       .value_type = &int_type,
                       .values = {std::any(2)},
                       .size = 1};
    static size_t read_index(const default_banked_term& kept) {
        return std::get<term::param>(kept.built.content).index;
    }
};

}

TEST_F(DefaultTermBankTableTest, AKeyNeverInsertedIsNotFound) {
    EXPECT_EQ(sut.find("key"), nullptr);
}

TEST_F(DefaultTermBankTableTest, AnInsertedKeyFindsItsTerms) {
    sut.insert("key", std::make_shared<const bank_t>(bank_t{first, second}));
    const default_term_bank_table::terms_t found = sut.find("key");
    ASSERT_NE(found, nullptr);
    ASSERT_EQ(found->size(), 2u);
    EXPECT_EQ(read_index((*found)[0]), 0u);
    EXPECT_EQ(read_index((*found)[1]), 1u);
    EXPECT_EQ(sut.find("other"), nullptr);
}

TEST_F(DefaultTermBankTableTest, AFoundBankIsTheOneInserted) {
    const default_term_bank_table::terms_t inserted = std::make_shared<const bank_t>(bank_t{first});
    sut.insert("key", inserted);
    EXPECT_EQ(sut.find("key"), inserted);
}

TEST_F(DefaultTermBankTableTest, AnEmptyBankIsFoundAsEmpty) {
    sut.insert("key", std::make_shared<const bank_t>());
    const default_term_bank_table::terms_t found = sut.find("key");
    ASSERT_NE(found, nullptr);
    EXPECT_TRUE(found->empty());
}

TEST_F(DefaultTermBankTableTest, InsertingAKeyAgainKeepsItsFirstTerms) {
    sut.insert("key", std::make_shared<const bank_t>(bank_t{first}));
    sut.insert("key", std::make_shared<const bank_t>(bank_t{second}));
    ASSERT_EQ(sut.find("key")->size(), 1u);
    EXPECT_EQ(read_index(sut.find("key")->front()), 0u);
}

TEST_F(DefaultTermBankTableTest, ABankFoundStaysWhereItIsWhenOthersAreInserted) {
    const default_term_bank_table::terms_t inserted = std::make_shared<const bank_t>(bank_t{first});
    sut.insert("key", inserted);
    for (int index = 0; index < 100; ++index)
        sut.insert("other" + std::to_string(index), std::make_shared<const bank_t>(bank_t{second}));
    EXPECT_EQ(sut.find("key"), inserted);
}

TEST_F(DefaultTermBankTableTest, HoldingMoreTermsThanTheCapDropsTheBankInsertedFirst) {
    default_term_bank_table capped{3};
    capped.insert("early", std::make_shared<const bank_t>(bank_t{first, second}));
    capped.insert("late", std::make_shared<const bank_t>(bank_t{second}));
    capped.insert("latest", std::make_shared<const bank_t>(bank_t{first}));
    EXPECT_EQ(capped.find("early"), nullptr);
    ASSERT_NE(capped.find("late"), nullptr);
    EXPECT_EQ(read_index(capped.find("late")->front()), 1u);
    ASSERT_NE(capped.find("latest"), nullptr);
    EXPECT_EQ(read_index(capped.find("latest")->front()), 0u);
}

TEST_F(DefaultTermBankTableTest, ABankFoundIsDroppedAfterTheBanksFoundOrInsertedSince) {
    default_term_bank_table capped{3};
    capped.insert("early", std::make_shared<const bank_t>(bank_t{first, second}));
    capped.insert("late", std::make_shared<const bank_t>(bank_t{second}));
    ASSERT_NE(capped.find("early"), nullptr);
    capped.insert("latest", std::make_shared<const bank_t>(bank_t{first}));
    EXPECT_EQ(capped.find("late"), nullptr);
    EXPECT_NE(capped.find("early"), nullptr);
    EXPECT_NE(capped.find("latest"), nullptr);
}

TEST_F(DefaultTermBankTableTest, ABankFoundKeepsItsTermsAfterTheTableDropsIt) {
    default_term_bank_table capped{1};
    capped.insert("early", std::make_shared<const bank_t>(bank_t{first}));
    const default_term_bank_table::terms_t found = capped.find("early");
    capped.insert("late", std::make_shared<const bank_t>(bank_t{second}));
    EXPECT_EQ(capped.find("early"), nullptr);
    ASSERT_EQ(found->size(), 1u);
    EXPECT_EQ(read_index(found->front()), 0u);
}

TEST_F(DefaultTermBankTableTest, ABankLargerThanTheCapIsNotKept) {
    default_term_bank_table capped{1};
    capped.insert("kept", std::make_shared<const bank_t>(bank_t{first}));
    capped.insert("large", std::make_shared<const bank_t>(bank_t{first, second}));
    EXPECT_EQ(capped.find("large"), nullptr);
    EXPECT_NE(capped.find("kept"), nullptr);
}
