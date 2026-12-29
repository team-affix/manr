#include <cstddef>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/informative_wire_ranker.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using weights_t = std::vector<std::optional<double>>;

struct MockWeighWires {
    MOCK_METHOD(weights_t, weigh_wires,
                (const std::vector<const bit_column*>&, const std::vector<const bit_column*>&, const bit_column&),
                (const));
};

// Three candidates over two rows; one given wire.
struct InformativeWireRankerTest : public ::testing::Test {
    NiceMock<MockWeighWires> weigh_wires;
    informative_wire_ranker<NiceMock<MockWeighWires>> sut{weigh_wires};

    const bit_column output = bit_column::pack({true, false});
    const bit_column first = bit_column::pack({true, true});
    const bit_column second = bit_column::pack({false, true});
    const bit_column third = bit_column::pack({true, false});
    std::vector<const bit_column*> given{&first};
    std::vector<const bit_column*> candidates{&first, &second, &third};
};

}

TEST_F(InformativeWireRankerTest, WeighsTheCandidatesBesideTheGivenWiresOnTheOutput) {
    EXPECT_CALL(weigh_wires, weigh_wires(given, candidates, output)).WillOnce(Return(weights_t(3)));
    sut.rank_wires(given, candidates, output, 3);
}

TEST_F(InformativeWireRankerTest, RanksTheHeaviestFirst) {
    ON_CALL(weigh_wires, weigh_wires(_, _, _)).WillByDefault(Return(weights_t{1.0, 3.0, 2.0}));
    EXPECT_EQ(sut.rank_wires(given, candidates, output, 3), (std::vector<size_t>{1, 2, 0}));
}

TEST_F(InformativeWireRankerTest, AWireOfNoWeightRanksAsOneWeighingNothingAndTiesKeepTheCandidatesOrder) {
    ON_CALL(weigh_wires, weigh_wires(_, _, _)).WillByDefault(Return(weights_t{std::nullopt, 0.0, std::nullopt}));
    EXPECT_EQ(sut.rank_wires(given, candidates, output, 3), (std::vector<size_t>{0, 1, 2}));
}

TEST_F(InformativeWireRankerTest, GivesAtMostAsManyAsAskedFor) {
    ON_CALL(weigh_wires, weigh_wires(_, _, _)).WillByDefault(Return(weights_t{1.0, 3.0, 2.0}));
    EXPECT_EQ(sut.rank_wires(given, candidates, output, 1), (std::vector<size_t>{1}));
}
