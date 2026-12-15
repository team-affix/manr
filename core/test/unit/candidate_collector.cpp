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
using ::testing::ReturnRef;

struct MockGetSynthesizers {
    MOCK_METHOD(const std::vector<registered_synthesizer>&, get_synthesizers, (), (const));
};

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockSynthesize {
    MOCK_METHOD(definitions_t, synthesize,
                (const function_signature&, const std::vector<example>&));
};

// Three synthesizers are registered, first to third, each through `synthesize_registered`.
struct CandidateCollectorTest : public ::testing::Test {
    NiceMock<MockGetSynthesizers> get_synthesizers;
    candidate_collector<NiceMock<MockGetSynthesizers>> sut{get_synthesizers};

    NiceMock<MockSynthesize> first;
    NiceMock<MockSynthesize> second;
    NiceMock<MockSynthesize> third;
    std::vector<registered_synthesizer> registered{register_synthesizer(first), register_synthesizer(second),
                                                   register_synthesizer(third)};

    function_signature signature{.parameter_count = 1};
    std::vector<example> rows{example{.inputs = {true}, .output = false}};
    std::shared_ptr<const function_definition> one = make_definition("one");
    std::shared_ptr<const function_definition> two = make_definition("two");
    std::shared_ptr<const function_definition> three = make_definition("three");

    void SetUp() override {
        ON_CALL(get_synthesizers, get_synthesizers()).WillByDefault(ReturnRef(registered));
    }
    static definitions_t synthesize_registered(void* synthesizer, const function_signature& signature,
                                               const std::vector<example>& rows) {
        return static_cast<NiceMock<MockSynthesize>*>(synthesizer)->synthesize(signature, rows);
    }
    static registered_synthesizer register_synthesizer(NiceMock<MockSynthesize>& synthesizer) {
        return registered_synthesizer{.synthesizer = &synthesizer, .synthesize = &synthesize_registered};
    }
    static std::shared_ptr<const function_definition> make_definition(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 1, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(CandidateCollectorTest, EverySynthesizersCandidateIsCollectedInOrder) {
    ON_CALL(first, synthesize(_, _)).WillByDefault(Return(definitions_t{one}));
    ON_CALL(second, synthesize(_, _)).WillByDefault(Return(definitions_t{two}));
    ON_CALL(third, synthesize(_, _)).WillByDefault(Return(definitions_t{three}));
    EXPECT_EQ(sut.collect_candidates(signature, rows), (definitions_t{one, two, three}));
}

TEST_F(CandidateCollectorTest, EverySynthesizersListIsConcatenatedInRegistrationOrder) {
    ON_CALL(first, synthesize(_, _)).WillByDefault(Return(definitions_t{three, one}));
    ON_CALL(second, synthesize(_, _)).WillByDefault(Return(definitions_t{}));
    ON_CALL(third, synthesize(_, _)).WillByDefault(Return(definitions_t{two, three, one}));
    EXPECT_EQ(sut.collect_candidates(signature, rows), (definitions_t{three, one, two, three, one}));
}

TEST_F(CandidateCollectorTest, ASynthesizerWithNoCandidateAddsNothing) {
    ON_CALL(first, synthesize(_, _)).WillByDefault(Return(definitions_t{one}));
    ON_CALL(second, synthesize(_, _)).WillByDefault(Return(definitions_t{}));
    ON_CALL(third, synthesize(_, _)).WillByDefault(Return(definitions_t{three}));
    EXPECT_EQ(sut.collect_candidates(signature, rows), (definitions_t{one, three}));
}

TEST_F(CandidateCollectorTest, NoSynthesizerWithACandidateGivesNone) {
    EXPECT_TRUE(sut.collect_candidates(signature, rows).empty());
}

TEST_F(CandidateCollectorTest, EachSynthesizerIsAskedOnceInOrderWithTheSignatureAndRows) {
    InSequence in_order;
    EXPECT_CALL(first, synthesize(Ref(signature), Ref(rows))).WillOnce(Return(definitions_t{}));
    EXPECT_CALL(second, synthesize(Ref(signature), Ref(rows))).WillOnce(Return(definitions_t{}));
    EXPECT_CALL(third, synthesize(Ref(signature), Ref(rows))).WillOnce(Return(definitions_t{}));
    sut.collect_candidates(signature, rows);
}

TEST_F(CandidateCollectorTest, TheRegisteredSynthesizersAreReadOncePerCollection) {
    EXPECT_CALL(get_synthesizers, get_synthesizers()).WillOnce(ReturnRef(registered));
    sut.collect_candidates(signature, rows);
}

TEST_F(CandidateCollectorTest, WithNoSynthesizersThereAreNoCandidates) {
    const std::vector<registered_synthesizer> none;
    ON_CALL(get_synthesizers, get_synthesizers()).WillByDefault(ReturnRef(none));
    EXPECT_TRUE(sut.collect_candidates(signature, rows).empty());
}
