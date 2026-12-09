#include <any>
#include <map>
#include <memory>
#include <string>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/default_caching_enumerator.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using bank_t = std::vector<default_banked_term>;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockEnumerateTerms {
    MOCK_METHOD(bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
// A real map stands behind the table's two capabilities, so a key inserted is found again.
struct MockTermBankTable {
    MOCK_METHOD(const bank_t*, find, (const std::string&), (const));
    MOCK_METHOD(const bank_t&, insert, (std::string, bank_t));
};

// Values print as their int; the table is a map the mocks read and write. The enumerator gives one term, `x0`.
struct DefaultCachingEnumeratorTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockTermBankTable> table;
    default_caching_enumerator<NiceMock<MockEnumerateTerms>, NiceMock<MockPrintValue>, NiceMock<MockTermBankTable>,
                       NiceMock<MockTermBankTable>>
        sut{enumerate_terms, print_value, table, table};

    std::map<std::string, bank_t> stored;
    type int_type{.content = std::type_index(typeid(int))};
    type other_type{.content = std::type_index(typeid(long))};
    std::vector<const type*> parameter_types{&int_type};
    inputs_t inputs{{std::any(1)}, {std::any(2)}};
    bank_t bank{default_banked_term{.built = term{.content = term::param{.index = 0}},
                            .value_type = &int_type,
                            .values = {std::any(1), std::any(2)},
                            .size = 1}};

    void SetUp() override {
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(table, find(_)).WillByDefault([this](const std::string& key) -> const bank_t* {
            const auto found = stored.find(key);
            return found == stored.end() ? nullptr : &found->second;
        });
        ON_CALL(table, insert(_, _)).WillByDefault([this](std::string key, bank_t terms) -> const bank_t& {
            return stored[key] = std::move(terms);
        });
        ON_CALL(enumerate_terms, enumerate_terms(_, _)).WillByDefault(Return(bank));
    }
};

}

TEST_F(DefaultCachingEnumeratorTest, InputsMetFirstAreEnumeratedAndCached) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(parameter_types, _)).WillOnce(Return(bank));
    const bank_t& found = sut.enumerate_terms(parameter_types, inputs);
    ASSERT_EQ(found.size(), 1u);
    EXPECT_EQ(found[0].value_type, &int_type);
    ASSERT_EQ(stored.size(), 1u);
    EXPECT_EQ(&found, &stored.begin()->second);
}

TEST_F(DefaultCachingEnumeratorTest, TheSameInputsMetAgainAreNotEnumeratedAgain) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(1);
    const bank_t& first = sut.enumerate_terms(parameter_types, inputs);
    const bank_t& second = sut.enumerate_terms(parameter_types, inputs);
    EXPECT_EQ(&first, &second);
}

TEST_F(DefaultCachingEnumeratorTest, OtherInputValuesAreEnumeratedOnTheirOwn) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(2);
    sut.enumerate_terms(parameter_types, inputs);
    sut.enumerate_terms(parameter_types, {{std::any(1)}, {std::any(3)}});
    EXPECT_EQ(stored.size(), 2u);
}

TEST_F(DefaultCachingEnumeratorTest, OtherRowCountsAreEnumeratedOnTheirOwn) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(2);
    sut.enumerate_terms(parameter_types, {{std::any(1)}});
    sut.enumerate_terms(parameter_types, {{std::any(1)}, {std::any(1)}});
}

TEST_F(DefaultCachingEnumeratorTest, OtherParameterTypesAreEnumeratedOnTheirOwn) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(2);
    sut.enumerate_terms(parameter_types, inputs);
    sut.enumerate_terms({&other_type}, inputs);
}

TEST_F(DefaultCachingEnumeratorTest, EachInputIsPrintedUnderItsParameterType) {
    EXPECT_CALL(print_value, print_value(&int_type, _)).Times(2);
    sut.enumerate_terms(parameter_types, inputs);
}

TEST_F(DefaultCachingEnumeratorTest, AnEmptyBankIsCachedToo) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).WillOnce(Return(bank_t{}));
    EXPECT_TRUE(sut.enumerate_terms(parameter_types, inputs).empty());
    EXPECT_TRUE(sut.enumerate_terms(parameter_types, inputs).empty());
}
