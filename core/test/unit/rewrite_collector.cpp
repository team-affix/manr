#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/rewrite_collector.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using rewrites_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockRewriteCut {
    MOCK_METHOD(rewrites_t, rewrite_cut, (const traced_cut&), (const));
};

// Two rewriters; each gives nothing unless a test says so.
struct RewriteCollectorTest : public ::testing::Test {
    NiceMock<MockRewriteCut> first_rewriter;
    NiceMock<MockRewriteCut> second_rewriter;
    rewrite_collector<NiceMock<MockRewriteCut>, NiceMock<MockRewriteCut>> sut{first_rewriter, second_rewriter};

    type int_type{.content = std::type_index(typeid(int))};
    expression model{.parameter_types = {&int_type}, .root = 1, .nodes = {}};
    traced_cut traced{.cut = cut{.expression = &model, .root = 1, .frontier = {}},
                      .region = cut_region{.interior = {1}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_types = {&int_type}, .return_type = &int_type},
                      .rows = {}};

    void SetUp() override {
        ON_CALL(first_rewriter, rewrite_cut(_)).WillByDefault(Return(rewrites_t{}));
        ON_CALL(second_rewriter, rewrite_cut(_)).WillByDefault(Return(rewrites_t{}));
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(RewriteCollectorTest, EveryRewriterIsHandedTheCut) {
    EXPECT_CALL(first_rewriter, rewrite_cut(::testing::Ref(traced))).WillOnce(Return(rewrites_t{}));
    EXPECT_CALL(second_rewriter, rewrite_cut(::testing::Ref(traced))).WillOnce(Return(rewrites_t{}));
    sut.rewrite_cut(traced);
}

TEST_F(RewriteCollectorTest, TheRewritesAreConcatenatedInTheRewritersOrder) {
    const std::shared_ptr<const function_definition> a = make_named("a");
    const std::shared_ptr<const function_definition> b = make_named("b");
    const std::shared_ptr<const function_definition> c = make_named("c");
    ON_CALL(first_rewriter, rewrite_cut(_)).WillByDefault(Return(rewrites_t{a, b}));
    ON_CALL(second_rewriter, rewrite_cut(_)).WillByDefault(Return(rewrites_t{c}));
    EXPECT_EQ(sut.rewrite_cut(traced), (rewrites_t{a, b, c}));
}

TEST_F(RewriteCollectorTest, NoRewritesGiveNothing) {
    EXPECT_TRUE(sut.rewrite_cut(traced).empty());
}

TEST_F(RewriteCollectorTest, ARewriterWithNothingAddsNothing) {
    const std::shared_ptr<const function_definition> c = make_named("c");
    ON_CALL(second_rewriter, rewrite_cut(_)).WillByDefault(Return(rewrites_t{c}));
    EXPECT_EQ(sut.rewrite_cut(traced), (rewrites_t{c}));
}

TEST_F(RewriteCollectorTest, NoRewritersGiveNothing) {
    const rewrite_collector<> empty{};
    EXPECT_TRUE(empty.rewrite_cut(traced).empty());
}
