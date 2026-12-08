#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cycle_detector.hpp"
#include "value_objects/node.hpp"

namespace {

// `target` is the expression something is put into. Definitions are built with an expression of one node, which is
// a param, a call to the given definitions, or a reference to one. Types and callables are never read.
struct CycleDetectorTest : public ::testing::Test {
    cycle_detector sut;
    std::shared_ptr<expression> target =
        std::make_shared<expression>(expression{.parameter_types = {}, .root = 1, .nodes = {}});
    std::shared_ptr<const function_definition> primitive = std::make_shared<const function_definition>(
        function_definition{.name = "primitive", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> defined_by_target = std::make_shared<const function_definition>(
        function_definition{.name = "target", .function_type = nullptr, .callable = {}, .expression = target});

    static std::shared_ptr<function_definition> make_defined(node content) {
        std::shared_ptr<expression> defining =
            std::make_shared<expression>(expression{.parameter_types = {}, .root = 1, .nodes = {}});
        defining->nodes.emplace(1, std::move(content));
        return std::make_shared<function_definition>(
            function_definition{.name = "defined", .function_type = nullptr, .callable = {}, .expression = defining});
    }
    static node make_call(std::shared_ptr<const function_definition> called, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(called), .children = std::move(children)}};
    }
};

}

TEST_F(CycleDetectorTest, APrimitiveMakesNoCycle) {
    EXPECT_FALSE(sut.detect_cycle(*primitive, target.get()));
}

TEST_F(CycleDetectorTest, TheDefinitionOfTheExpressionItselfMakesACycle) {
    EXPECT_TRUE(sut.detect_cycle(*defined_by_target, target.get()));
}

TEST_F(CycleDetectorTest, ADefinitionWhoseExpressionHasOnlyAParamMakesNoCycle) {
    const std::shared_ptr<function_definition> placed = make_defined(node{.content = node::param{.index = 0}});
    EXPECT_FALSE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, ADefinitionCallingOnlyPrimitivesMakesNoCycle) {
    const std::shared_ptr<function_definition> placed = make_defined(make_call(primitive, {}));
    EXPECT_FALSE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, ADefinitionCallingTheExpressionsDefinitionMakesACycle) {
    const std::shared_ptr<function_definition> placed = make_defined(make_call(defined_by_target, {}));
    EXPECT_TRUE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, ADefinitionReferencingTheExpressionsDefinitionMakesACycle) {
    const std::shared_ptr<function_definition> placed =
        make_defined(node{.content = node::reference{.definition = defined_by_target}});
    EXPECT_TRUE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, ADefinitionReferencingAPrimitiveMakesNoCycle) {
    const std::shared_ptr<function_definition> placed =
        make_defined(node{.content = node::reference{.definition = primitive}});
    EXPECT_FALSE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, ACycleReachedSeveralDefinitionsDownIsDetected) {
    const std::shared_ptr<function_definition> lower = make_defined(make_call(defined_by_target, {}));
    const std::shared_ptr<function_definition> middle =
        make_defined(node{.content = node::reference{.definition = lower}});
    const std::shared_ptr<function_definition> placed = make_defined(make_call(middle, {}));
    EXPECT_TRUE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, AnyNodeOfTheExpressionCanReachTheTarget) {
    const std::shared_ptr<function_definition> placed = make_defined(make_call(primitive, {2, 3}));
    placed->expression->nodes.emplace(2, make_call(primitive, {}));
    placed->expression->nodes.emplace(3, make_call(defined_by_target, {}));
    EXPECT_TRUE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, ADefinitionReachedTwiceWithoutTheTargetMakesNoCycle) {
    const std::shared_ptr<function_definition> shared = make_defined(make_call(primitive, {}));
    const std::shared_ptr<function_definition> placed = make_defined(make_call(shared, {2}));
    placed->expression->nodes.emplace(2, make_call(shared, {}));
    EXPECT_FALSE(sut.detect_cycle(*placed, target.get()));
}

TEST_F(CycleDetectorTest, DefinitionsThatReachEachOtherButNotTheTargetMakeNoCycleAndEndTheSearch) {
    const std::shared_ptr<function_definition> first = make_defined(make_call(primitive, {}));
    const std::shared_ptr<function_definition> second = make_defined(make_call(first, {}));
    first->expression->nodes.at(1) = make_call(second, {});
    const bool detected = sut.detect_cycle(*first, target.get());
    first->expression->nodes.clear();
    EXPECT_FALSE(detected);
}
