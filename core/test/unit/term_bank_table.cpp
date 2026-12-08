#include <any>
#include <cstddef>
#include <string>
#include <typeindex>
#include <variant>
#include <gtest/gtest.h>
#include "infrastructure/term_bank_table.hpp"
#include "value_objects/type.hpp"

namespace {

struct TermBankTableTest : public ::testing::Test {
    term_bank_table sut;
    type int_type{.content = std::type_index(typeid(int))};
    banked_term first{.built = term{.content = term::param{.index = 0}},
                      .value_type = &int_type,
                      .values = {std::any(1)},
                      .size = 1};
    banked_term second{.built = term{.content = term::param{.index = 1}},
                       .value_type = &int_type,
                       .values = {std::any(2)},
                       .size = 1};
    static size_t read_index(const banked_term& kept) {
        return std::get<term::param>(kept.built.content).index;
    }
};

}

TEST_F(TermBankTableTest, AKeyNeverInsertedIsNotFound) {
    EXPECT_EQ(sut.find("key"), nullptr);
}

TEST_F(TermBankTableTest, AnInsertedKeyFindsItsTerms) {
    sut.insert("key", {first, second});
    const term_bank_table::terms_t* const found = sut.find("key");
    ASSERT_NE(found, nullptr);
    ASSERT_EQ(found->size(), 2u);
    EXPECT_EQ(read_index((*found)[0]), 0u);
    EXPECT_EQ(read_index((*found)[1]), 1u);
    EXPECT_EQ(sut.find("other"), nullptr);
}

TEST_F(TermBankTableTest, InsertGivesTheStoredTerms) {
    const term_bank_table::terms_t& inserted = sut.insert("key", {first});
    EXPECT_EQ(&inserted, sut.find("key"));
}

TEST_F(TermBankTableTest, AnEmptyBankIsFoundAsEmpty) {
    sut.insert("key", {});
    const term_bank_table::terms_t* const found = sut.find("key");
    ASSERT_NE(found, nullptr);
    EXPECT_TRUE(found->empty());
}

TEST_F(TermBankTableTest, InsertingAKeyAgainReplacesItsTerms) {
    sut.insert("key", {first});
    sut.insert("key", {second});
    ASSERT_EQ(sut.find("key")->size(), 1u);
    EXPECT_EQ(read_index(sut.find("key")->front()), 1u);
}

TEST_F(TermBankTableTest, ABankFoundStaysWhereItIsWhenOthersAreInserted) {
    const term_bank_table::terms_t& inserted = sut.insert("key", {first});
    for (int index = 0; index < 100; ++index)
        sut.insert("other" + std::to_string(index), {second});
    EXPECT_EQ(&inserted, sut.find("key"));
}
