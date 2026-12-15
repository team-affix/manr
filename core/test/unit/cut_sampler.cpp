#include <cstddef>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_sampler.hpp"

using ::testing::NiceMock;
using ::testing::Return;
using ::testing::_;

namespace {

struct MockFindCuts {
    MOCK_METHOD(std::vector<cut>, find_cuts, (expression&));
};

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

struct CutSamplerTest : public ::testing::Test {
    NiceMock<MockFindCuts> find_cuts;
    NiceMock<MockDraw> draw;
    expression model{.parameter_count = 0, .roots = {}, .nodes = {}};

    std::vector<cut> make_cuts(size_t count) {
        std::vector<cut> cuts;
        for (size_t index = 0; index < count; ++index)
            cuts.push_back(cut{.expression = &model, .root = index, .frontier = {}});
        return cuts;
    }

    std::vector<node_id> read_roots(const std::vector<cut>& cuts) {
        std::vector<node_id> roots;
        for (const cut& found : cuts)
            roots.push_back(found.root);
        return roots;
    }
};

}

TEST_F(CutSamplerTest, AModelWithFewerCutsThanTheSampleGivesThemAll) {
    cut_sampler<MockFindCuts, MockDraw> sut(find_cuts, draw, 5);
    EXPECT_CALL(find_cuts, find_cuts(_)).WillOnce(Return(make_cuts(3)));
    EXPECT_CALL(draw, draw(_)).WillRepeatedly(Return(0));
    EXPECT_EQ(read_roots(sut.find_cuts(model)), (std::vector<node_id>{0, 1, 2}));
}

TEST_F(CutSamplerTest, EachPlaceTakesTheDrawnCutAmongThoseNotTakenYet) {
    cut_sampler<MockFindCuts, MockDraw> sut(find_cuts, draw, 2);
    EXPECT_CALL(find_cuts, find_cuts(_)).WillOnce(Return(make_cuts(4)));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(3));
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(2));
    EXPECT_EQ(read_roots(sut.find_cuts(model)), (std::vector<node_id>{3, 0}));
}

TEST_F(CutSamplerTest, NoCutsGivesNone) {
    cut_sampler<MockFindCuts, MockDraw> sut(find_cuts, draw, 2);
    EXPECT_CALL(find_cuts, find_cuts(_)).WillOnce(Return(std::vector<cut>{}));
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_TRUE(sut.find_cuts(model).empty());
}
