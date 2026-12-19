#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/boolean_gate_store.hpp"
#include "value_objects/function_definition.hpp"

namespace {

struct BooleanGateStoreTest : public ::testing::Test {
    boolean_gate_store store;
    std::shared_ptr<const function_definition> gate = std::make_shared<const function_definition>();
};

}

TEST_F(BooleanGateStoreTest, HasNoGateForAnyTableAtFirst) {
    for (size_t table = 0; table < 16; ++table) EXPECT_EQ(store.get_gate(table), nullptr);
}

TEST_F(BooleanGateStoreTest, GivesBackTheGateSetForATableAndNoOther) {
    store.set_gate(6, gate);
    EXPECT_EQ(store.get_gate(6), gate);
    for (size_t table = 0; table < 16; ++table)
        if (table != 6) EXPECT_EQ(store.get_gate(table), nullptr);
}

TEST_F(BooleanGateStoreTest, ThrowsOnATablePastSixteen) {
    EXPECT_THROW(store.get_gate(16), std::out_of_range);
}
