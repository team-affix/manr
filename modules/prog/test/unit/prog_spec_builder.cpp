#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_spec_builder.hpp"

using ::testing::_;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Return;

namespace {

struct MockFindHole {
    MOCK_METHOD(const expr::var*, find_hole, (const expr*));
};

constexpr uint32_t k_point = 40;

struct ProgSpecBuilderTest : ::testing::Test {
    ProgSpecBuilderTest() {
        ON_CALL(find_hole, find_hole(_)).WillByDefault(Return(nullptr));
    }
    ::testing::NiceMock<MockFindHole> find_hole;
    prog_spec_builder<MockFindHole> builder{find_hole, k_point};
    const expr first{expr::functor{.id = 101, .args = {}}};
    const expr second{expr::functor{.id = 102, .args = {}}};
    const expr output{expr::functor{.id = 107, .args = {}}};
    const expr other{expr::functor{.id = 108, .args = {}}};
    const expr hole{expr::var{.index = 2}};
    const expr pair{expr::functor{.id = k_point, .args = {&first, &second}}};
};

}

TEST_F(ProgSpecBuilderTest, EachInputIsAnEnvironmentAndEachOutputIsWantedEqual) {
    const prog_spec spec = builder.build_spec({{.input = &first, .output = &output}, {.input = &second, .output = &other}});
    EXPECT_THAT(spec.envs, ElementsAre(ElementsAre(&first), ElementsAre(&second)));
    EXPECT_THAT(spec.outputs, ElementsAre(&output, &other));
    EXPECT_EQ(spec.relation, k_prog_relation_equal);
}

TEST_F(ProgSpecBuilderTest, ATupleInputIsSeveralInputs) {
    const prog_spec spec = builder.build_spec({{.input = &pair, .output = &output}});
    EXPECT_THAT(spec.envs, ElementsAre(ElementsAre(&first, &second)));
}

TEST_F(ProgSpecBuilderTest, ASampleHoldingAHoleIsLeftOut) {
    ON_CALL(find_hole, find_hole(&other)).WillByDefault(Return(&std::get<expr::var>(hole.content)));
    const prog_spec spec = builder.build_spec({{.input = &first, .output = &other}, {.input = &other, .output = &output},
                                               {.input = &second, .output = &output}});
    EXPECT_THAT(spec.envs, ElementsAre(ElementsAre(&second)));
    EXPECT_THAT(spec.outputs, ElementsAre(&output));
}

TEST_F(ProgSpecBuilderTest, NoSamplesStateAnEmptySpecification) {
    const prog_spec spec = builder.build_spec({});
    EXPECT_THAT(spec.envs, IsEmpty());
    EXPECT_THAT(spec.outputs, IsEmpty());
}
