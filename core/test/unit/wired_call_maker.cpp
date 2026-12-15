#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wired_call_maker.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;

struct MockWriteTerms {
    MOCK_METHOD(expression_t, write_terms, (size_t, const std::vector<term>&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, expression_t));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using maker_t = wired_call_maker<NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// The helper takes three inputs. The terms written are kept in `written` and become `written_expression`; the
// definition made is `made`, under the name "wired".
struct WiredCallMakerTest : public ::testing::Test {
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;
    maker_t sut{write_terms, make_definition, make_name};

    definition_t helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper", .parameter_count = 3, .callable = {}, .expression = nullptr});
    expression_t written_expression =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}});
    definition_t made = std::make_shared<const function_definition>(
        function_definition{.name = "wired", .parameter_count = 2, .callable = {}, .expression = written_expression});
    std::vector<term> written;

    void SetUp() override {
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written = terms;
                return written_expression;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
        ON_CALL(make_name, make_name()).WillByDefault(Return("wired"));
    }
    std::vector<size_t> written_params() const {
        std::vector<size_t> params;
        for (const term& child : std::get<term::call>(written.front().content).children)
            params.push_back(std::get<term::param>(child.content).index);
        return params;
    }
};

}

TEST_F(WiredCallMakerTest, OneTermIsWrittenOverTheInputCount) {
    EXPECT_CALL(write_terms, write_terms(2, _)).WillOnce([this](size_t, const std::vector<term>& terms) {
        written = terms;
        return written_expression;
    });
    sut.make_wired_call(helper, {1, 0, 1}, 2);
    EXPECT_EQ(written.size(), 1u);
}

TEST_F(WiredCallMakerTest, TheTermIsACallOfTheHelper) {
    sut.make_wired_call(helper, {1, 0, 1}, 2);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(std::get<term::call>(written.front().content).definition, helper);
}

TEST_F(WiredCallMakerTest, EachOfTheHelpersParamsIsHandedTheInputTheWiringNames) {
    sut.make_wired_call(helper, {1, 0, 1}, 2);
    EXPECT_EQ(written_params(), (std::vector<size_t>{1, 0, 1}));
}

TEST_F(WiredCallMakerTest, AStraightWiringPassesTheInputsInOrder) {
    sut.make_wired_call(helper, {0, 1, 2}, 3);
    EXPECT_EQ(written_params(), (std::vector<size_t>{0, 1, 2}));
}

TEST_F(WiredCallMakerTest, TheWrittenExpressionIsMadeADefinitionUnderANewName) {
    InSequence order;
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("fresh"));
    EXPECT_CALL(make_definition, make_definition(std::string("fresh"), written_expression)).WillOnce(Return(made));
    EXPECT_EQ(sut.make_wired_call(helper, {1, 0, 1}, 2), made);
}
