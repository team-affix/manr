#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_column_hasher.hpp"
#include "value_objects/bit_column.hpp"

namespace {

// Two evaluations; in the first, nodes 1 and 2 give 01 and 3 gives 10; in the second, 1 and 2 give 1 and 3 gives 1.
struct DagColumnHasherTest : public ::testing::Test {
    dag_column_hasher sut;
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    std::vector<evaluation*> both{&first, &second};

    void SetUp() override {
        first.records.emplace(1, record{.outputs = bit_column::pack({false, true}), .steps = 0, .evaluations = {}});
        first.records.emplace(2, record{.outputs = bit_column::pack({false, true}), .steps = 1, .evaluations = {}});
        first.records.emplace(3, record{.outputs = bit_column::pack({true, false}), .steps = 1, .evaluations = {}});
        second.records.emplace(1, record{.outputs = bit_column::pack({true}), .steps = 0, .evaluations = {}});
        second.records.emplace(2, record{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}});
        second.records.emplace(3, record{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}});
    }
};

}

TEST_F(DagColumnHasherTest, NodesWithEqualBitsInEveryEvaluationHashAlike) {
    EXPECT_EQ(sut.hash_columns(1, both), sut.hash_columns(2, both));
}

TEST_F(DagColumnHasherTest, NodesWithOtherBitsInSomeEvaluationHashApart) {
    EXPECT_NE(sut.hash_columns(1, both), sut.hash_columns(3, both));
}

TEST_F(DagColumnHasherTest, TheHashDoesNotDependOnTheOrderOfTheEvaluations) {
    EXPECT_EQ(sut.hash_columns(3, both), sut.hash_columns(3, std::vector<evaluation*>{&second, &first}));
}

TEST_F(DagColumnHasherTest, TheSameBitsInAnotherEvaluationHashApart) {
    // Node 1's bits under the second evaluation, put in a third: equal bits, another place.
    evaluation third{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    third.records.emplace(1, record{.outputs = bit_column::pack({true}), .steps = 0, .evaluations = {}});
    EXPECT_NE(sut.hash_columns(1, std::vector<evaluation*>{&second}),
              sut.hash_columns(1, std::vector<evaluation*>{&third}));
}
