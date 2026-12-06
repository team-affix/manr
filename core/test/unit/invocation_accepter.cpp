#include <memory>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/invocation_accepter.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockSetAccepted {
    MOCK_METHOD(void, set_accepted, (invocation*));
};

// The registry only builds inputs.
struct InvocationAccepterTest : public ::testing::Test {
    invocation_registry registry;
    MockSetAccepted set_accepted;
    invocation_accepter<MockSetAccepted> sut{set_accepted};
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    owned_t root = registry.make_invocation(syntax, {});
};

}

TEST_F(InvocationAccepterTest, AnInvocationThatCalledNothingIsSetAcceptedAlone) {
    root->place_record(1, record{.output = {}, .steps = 0, .subcalls = {}});
    EXPECT_CALL(set_accepted, set_accepted(root.get())).Times(1);
    sut.accept_invocation(*root);
}

TEST_F(InvocationAccepterTest, EverythingTheInvocationCalledIsSetAcceptedOnce) {
    owned_t middle = registry.make_invocation(syntax, {});
    owned_t inner = registry.make_invocation(syntax, {});
    owned_t sibling = registry.make_invocation(syntax, {});
    invocation* const middle_address = middle.get();
    invocation* const inner_address = inner.get();
    invocation* const sibling_address = sibling.get();
    middle->place_record(2, record{.output = {}, .steps = 0, .subcalls = {}});
    middle->attach_subcall(2, std::move(inner));
    root->place_record(1, record{.output = {}, .steps = 0, .subcalls = {}});
    root->attach_subcall(1, std::move(middle));
    root->attach_subcall(1, std::move(sibling));
    EXPECT_CALL(set_accepted, set_accepted(root.get())).Times(1);
    EXPECT_CALL(set_accepted, set_accepted(middle_address)).Times(1);
    EXPECT_CALL(set_accepted, set_accepted(inner_address)).Times(1);
    EXPECT_CALL(set_accepted, set_accepted(sibling_address)).Times(1);
    sut.accept_invocation(*root);
}
