#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/model_store.hpp"

namespace {

struct ModelStoreTest : public ::testing::Test {
    model_store sut;
};

}

TEST_F(ModelStoreTest, ANewStoreKeepsNoModel) {
    EXPECT_EQ(sut.get_model(), nullptr);
}

TEST_F(ModelStoreTest, TheModelSetIsGotBack) {
    const std::shared_ptr<const function_definition> model = std::make_shared<const function_definition>(
        function_definition{.name = "model", .parameter_count = 1, .callable = {}, .expression = nullptr});
    sut.set_model(model);
    EXPECT_EQ(sut.get_model(), model);
}
