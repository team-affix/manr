#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/candidate_collector.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockSynthesize {
    MOCK_METHOD(std::shared_ptr<const function_definition>, synthesize,
                (const function_signature&, const std::vector<example>&));
};

struct CandidateCollectorTest : public ::testing::Test {
    NiceMock<MockSynthesize> first;
    NiceMock<MockSynthesize> second;
    NiceMock<MockSynthesize> third;
    candidate_collector<NiceMock<MockSynthesize>, NiceMock<MockSynthesize>, NiceMock<MockSynthesize>> sut{
        first, second, third};

    function_signature signature{.parameter_types = {}, .return_type = nullptr};
    std::vector<example> rows{example{.inputs = {}, .output = {}}};
    std::shared_ptr<const function_definition> one = make_definition("one");
    std::shared_ptr<const function_definition> two = make_definition("two");
    std::shared_ptr<const function_definition> three = make_definition("three");

    static std::shared_ptr<const function_definition> make_definition(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(CandidateCollectorTest, EverySynthesizersCandidateIsCollectedInOrder) {
    ON_CALL(first, synthesize(_, _)).WillByDefault(Return(one));
    ON_CALL(second, synthesize(_, _)).WillByDefault(Return(two));
    ON_CALL(third, synthesize(_, _)).WillByDefault(Return(three));
    EXPECT_EQ(sut.collect_candidates(signature, rows),
              (std::vector<std::shared_ptr<const function_definition>>{one, two, three}));
}

TEST_F(CandidateCollectorTest, ASynthesizerWithNoCandidateIsSkipped) {
    ON_CALL(first, synthesize(_, _)).WillByDefault(Return(one));
    ON_CALL(second, synthesize(_, _)).WillByDefault(Return(nullptr));
    ON_CALL(third, synthesize(_, _)).WillByDefault(Return(three));
    EXPECT_EQ(sut.collect_candidates(signature, rows),
              (std::vector<std::shared_ptr<const function_definition>>{one, three}));
}

TEST_F(CandidateCollectorTest, NoSynthesizerWithACandidateGivesNone) {
    EXPECT_TRUE(sut.collect_candidates(signature, rows).empty());
}

TEST_F(CandidateCollectorTest, EachSynthesizerIsAskedOnceInOrderWithTheSignatureAndRows) {
    InSequence in_order;
    EXPECT_CALL(first, synthesize(Ref(signature), Ref(rows))).WillOnce(Return(nullptr));
    EXPECT_CALL(second, synthesize(Ref(signature), Ref(rows))).WillOnce(Return(nullptr));
    EXPECT_CALL(third, synthesize(Ref(signature), Ref(rows))).WillOnce(Return(nullptr));
    sut.collect_candidates(signature, rows);
}

TEST_F(CandidateCollectorTest, WithNoSynthesizersThereAreNoCandidates) {
    candidate_collector<> empty{};
    EXPECT_TRUE(empty.collect_candidates(signature, rows).empty());
}
