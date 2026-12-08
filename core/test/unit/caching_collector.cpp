#include <any>
#include <map>
#include <memory>
#include <string>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/caching_collector.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockCollectCandidates {
    MOCK_METHOD(candidates_t, collect_candidates, (const function_signature&, const std::vector<example>&), (const));
};
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
// A real map stands behind the table's two capabilities, so a key inserted is found again.
struct MockCandidateTable {
    MOCK_METHOD(const candidates_t*, find, (const std::string&), (const));
    MOCK_METHOD(void, insert, (std::string, candidates_t));
};

// Values print as their int; the table is a map the mocks read and write.
struct CachingCollectorTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockCandidateTable> table;
    caching_collector<NiceMock<MockCollectCandidates>, NiceMock<MockPrintValue>, NiceMock<MockCandidateTable>,
                      NiceMock<MockCandidateTable>>
        sut{collect_candidates, print_value, table, table};

    std::map<std::string, candidates_t> stored;
    type int_type{.content = std::type_index(typeid(int))};
    type other_type{.content = std::type_index(typeid(bool))};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<example> rows{example{.inputs = {std::any(1)}, .output = std::any(2)}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .function_type = nullptr, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(table, find(_)).WillByDefault([this](const std::string& key) -> const candidates_t* {
            const auto found = stored.find(key);
            return found == stored.end() ? nullptr : &found->second;
        });
        ON_CALL(table, insert(_, _)).WillByDefault([this](std::string key, candidates_t candidates) {
            stored[key] = candidates;
        });
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(candidates_t{candidate}));
    }
};

}

TEST_F(CachingCollectorTest, ADataSetMetFirstIsCollectedAndCached) {
    EXPECT_CALL(collect_candidates, collect_candidates(signature, _)).WillOnce(Return(candidates_t{candidate}));
    EXPECT_EQ(sut.collect_candidates(signature, rows), candidates_t{candidate});
    EXPECT_EQ(stored.size(), 1u);
}

TEST_F(CachingCollectorTest, TheSameDataSetMetAgainIsNotCollectedAgain) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(1);
    sut.collect_candidates(signature, rows);
    EXPECT_EQ(sut.collect_candidates(signature, rows), candidates_t{candidate});
}

TEST_F(CachingCollectorTest, AnEmptyResultIsCachedToo) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).WillOnce(Return(candidates_t{}));
    EXPECT_TRUE(sut.collect_candidates(signature, rows).empty());
    EXPECT_TRUE(sut.collect_candidates(signature, rows).empty());
}

TEST_F(CachingCollectorTest, DifferentOutputsAreDifferentDataSets) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(2);
    sut.collect_candidates(signature, rows);
    sut.collect_candidates(signature, {example{.inputs = {std::any(1)}, .output = std::any(3)}});
}

TEST_F(CachingCollectorTest, DifferentInputsAreDifferentDataSets) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(2);
    sut.collect_candidates(signature, rows);
    sut.collect_candidates(signature, {example{.inputs = {std::any(4)}, .output = std::any(2)}});
}

TEST_F(CachingCollectorTest, DifferentSignaturesAreDifferentDataSets) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(2);
    sut.collect_candidates(signature, rows);
    sut.collect_candidates(function_signature{.parameter_types = {&other_type}, .return_type = &int_type}, rows);
}

TEST_F(CachingCollectorTest, MoreRowsAreADifferentDataSet) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(2);
    sut.collect_candidates(signature, rows);
    sut.collect_candidates(signature, {rows.front(), example{.inputs = {std::any(5)}, .output = std::any(6)}});
}
