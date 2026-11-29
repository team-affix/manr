#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/list_maker.hpp"
#include "value_objects/list_symbols.hpp"

using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Return;

namespace {

struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, (const std::vector<const expr*>&)));
};

struct ListMakerTest : ::testing::Test {
    list_symbols symbols{.nil = 1, .cons = 2, .append = 3, .reverse = 4, .map = 5, .filter = 6, .fold = 7,
                         .lambda = 8, .input = 9, .element = 9, .head = 9, .accumulator = 10};
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    list_maker<MockMakeFunctor> maker{make_functor, symbols};
    const expr one{expr::functor{.id = 100, .args = {}}};
    const expr two{expr::functor{.id = 101, .args = {}}};
    const expr nil{expr::functor{.id = 1, .args = {}}};
    const expr tail{expr::functor{.id = 2, .args = {&two, &nil}}};
    const expr list{expr::functor{.id = 2, .args = {&one, &tail}}};
};

}

TEST_F(ListMakerTest, AListIsAConsChainEndingInNil) {
    EXPECT_CALL(make_functor, make_functor(1u, IsEmpty())).WillOnce(Return(&nil));
    EXPECT_CALL(make_functor, make_functor(2u, ElementsAre(&two, &nil))).WillOnce(Return(&tail));
    EXPECT_CALL(make_functor, make_functor(2u, ElementsAre(&one, &tail))).WillOnce(Return(&list));
    EXPECT_EQ(maker.make_list({&one, &two}), &list);
}

TEST_F(ListMakerTest, TheEmptyListIsNil) {
    EXPECT_CALL(make_functor, make_functor(1u, IsEmpty())).WillOnce(Return(&nil));
    EXPECT_EQ(maker.make_list({}), &nil);
}
