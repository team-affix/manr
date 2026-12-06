#include <memory>
#include <stdexcept>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/data_row_store.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

// The registry only builds inputs here. It is declared first so that it outlives the store.
struct DataRowStoreTest : public ::testing::Test {
    invocation_registry registry;
    std::shared_ptr<const body> model = std::make_shared<const body>(std::vector<const type*>{});
    data_row_store sut;
};

}

TEST_F(DataRowStoreTest, ADataRowHasTheSlackItWasInsertedWith) {
    owned_t root = registry.make_invocation(model, {});
    const invocation* const row = root.get();
    sut.insert_data_row(std::move(root), 12);
    EXPECT_EQ(sut.get_slack(row), 12u);
}

TEST_F(DataRowStoreTest, SettingTheSlackOfOneRowLeavesTheOthers) {
    owned_t first = registry.make_invocation(model, {});
    owned_t second = registry.make_invocation(model, {});
    const invocation* const first_row = first.get();
    const invocation* const second_row = second.get();
    sut.insert_data_row(std::move(first), 12);
    sut.insert_data_row(std::move(second), 30);
    sut.set_slack(first_row, 5);
    EXPECT_EQ(sut.get_slack(first_row), 5u);
    EXPECT_EQ(sut.get_slack(second_row), 30u);
}

TEST_F(DataRowStoreTest, TheStoreOwnsItsRows) {
    {
        data_row_store scoped;
        scoped.insert_data_row(registry.make_invocation(model, {}), 1);
        EXPECT_EQ(registry.get_scratch_invocations(model.get()).size(), 1u);
    }
    EXPECT_TRUE(registry.get_scratch_invocations(model.get()).empty());
}

TEST_F(DataRowStoreTest, AnInvocationThatIsNotADataRowHasNoSlack) {
    const owned_t other = registry.make_invocation(model, {});
    EXPECT_THROW(sut.get_slack(other.get()), std::out_of_range);
    EXPECT_THROW(sut.set_slack(other.get(), 1), std::out_of_range);
}
