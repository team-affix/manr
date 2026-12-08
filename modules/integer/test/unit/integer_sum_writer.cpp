#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/integer_sum_writer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};

// The literal maker names each literal by its value, so a written term renders as text: a param as `x<index>`, a
// call as `name(children)` and a literal as its value.
struct IntegerSumWriterTest : public ::testing::Test {
    NiceMock<MockMakeLiteral> make_literal;
    type integer_type{.content = std::type_index(typeid(integer))};
    std::shared_ptr<const function_definition> add = make_named("add");
    std::shared_ptr<const function_definition> subtract = make_named("subtract");
    std::shared_ptr<const function_definition> multiply = make_named("multiply");
    integer_sum_writer<NiceMock<MockMakeLiteral>> sut{make_literal, &integer_type, add, subtract, multiply};

    void SetUp() override {
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([](const type*, std::any value) {
            return make_named(std::any_cast<const integer&>(value).str());
        });
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static term param(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    static std::string render(const term& written) {
        if (const term::param* read = std::get_if<term::param>(&written.content))
            return "x" + std::to_string(read->index);
        const term::call& called = std::get<term::call>(written.content);
        if (called.children.empty()) return called.definition->name;
        std::string text = called.definition->name + "(";
        for (size_t index = 0; index < called.children.size(); ++index)
            text += (index == 0 ? "" : ", ") + render(called.children[index]);
        return text + ")";
    }
    std::string write(std::vector<std::pair<integer, term>> summands, integer constant) {
        return render(sut.write_sum(std::move(summands), std::move(constant)));
    }
};

}

TEST_F(IntegerSumWriterTest, ASingleTermWithCoefficientOneIsTheTermAlone) {
    EXPECT_EQ(write({{integer(1), param(0)}}, integer(0)), "x0");
}

TEST_F(IntegerSumWriterTest, AnotherCoefficientMultipliesItsTerm) {
    EXPECT_EQ(write({{integer(3), param(0)}}, integer(0)), "multiply(3, x0)");
}

TEST_F(IntegerSumWriterTest, PositiveTermsAreAddedInTheirOrder) {
    EXPECT_EQ(write({{integer(1), param(0)}, {integer(1), param(1)}, {integer(2), param(2)}}, integer(0)),
              "add(add(x0, x1), multiply(2, x2))");
}

TEST_F(IntegerSumWriterTest, PositiveTermsComeBeforeNegativeOnes) {
    EXPECT_EQ(write({{integer(-1), param(0)}, {integer(1), param(1)}}, integer(0)), "subtract(x1, x0)");
}

TEST_F(IntegerSumWriterTest, ANegativeTermIsSubtractedByItsMagnitude) {
    EXPECT_EQ(write({{integer(3), param(0)}, {integer(-2), param(1)}}, integer(0)),
              "subtract(multiply(3, x0), multiply(2, x1))");
}

TEST_F(IntegerSumWriterTest, NegativeTermsKeepTheirOrderAfterThePositiveOnes) {
    EXPECT_EQ(write({{integer(-1), param(0)}, {integer(1), param(1)}, {integer(-1), param(2)}}, integer(0)),
              "subtract(subtract(x1, x0), x2)");
}

TEST_F(IntegerSumWriterTest, AZeroCoefficientLeavesItsTermOut) {
    EXPECT_EQ(write({{integer(0), param(0)}, {integer(2), param(1)}}, integer(0)), "multiply(2, x1)");
}

TEST_F(IntegerSumWriterTest, ASumOfOnlyNegativeTermsLeadsWithItsSignedCoefficient) {
    EXPECT_EQ(write({{integer(-1), param(0)}, {integer(-2), param(1)}}, integer(0)),
              "subtract(multiply(-1, x0), multiply(2, x1))");
}

TEST_F(IntegerSumWriterTest, APositiveConstantIsAddedLast) {
    EXPECT_EQ(write({{integer(1), param(0)}, {integer(-1), param(1)}}, integer(5)), "add(subtract(x0, x1), 5)");
}

TEST_F(IntegerSumWriterTest, ANegativeConstantIsSubtractedByItsMagnitude) {
    EXPECT_EQ(write({{integer(1), param(0)}}, integer(-5)), "subtract(x0, 5)");
}

TEST_F(IntegerSumWriterTest, AZeroConstantIsLeftOut) {
    EXPECT_EQ(write({{integer(2), param(0)}}, integer(0)), "multiply(2, x0)");
}

TEST_F(IntegerSumWriterTest, NoNonZeroCoefficientGivesTheConstantAsALiteral) {
    EXPECT_EQ(write({{integer(0), param(0)}}, integer(-7)), "-7");
}

TEST_F(IntegerSumWriterTest, NoSummandsAndAZeroConstantGiveTheLiteralZero) {
    EXPECT_EQ(write({}, integer(0)), "0");
}

TEST_F(IntegerSumWriterTest, EveryLiteralIsMadeOfTheIntegerType) {
    EXPECT_CALL(make_literal, make_literal(&integer_type, _)).Times(2);
    EXPECT_CALL(make_literal, make_literal(::testing::Ne(&integer_type), _)).Times(0);
    write({{integer(2), param(0)}}, integer(1));
}

TEST_F(IntegerSumWriterTest, CallsNameTheInjectedDefinitions) {
    const term written = sut.write_sum({{integer(1), param(0)}, {integer(-1), param(1)}}, integer(0));
    EXPECT_EQ(std::get<term::call>(written.content).definition, subtract);
}
