#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/example_deduplicator.hpp"

namespace {

struct ExampleDeduplicatorTest : public ::testing::Test {
    example_deduplicator sut;

    static example make_example(std::vector<bool> inputs, bool output) {
        return example{.inputs = std::move(inputs), .output = output};
    }
};

}

TEST_F(ExampleDeduplicatorTest, ExamplesWithDistinctInputsAreAllKeptInOrder) {
    const std::vector<example> given{make_example({true, false}, false), make_example({false, true}, true),
                                     make_example({true, true}, false)};
    EXPECT_EQ(sut.deduplicate(given), given);
}

TEST_F(ExampleDeduplicatorTest, AnExampleRepeatingEarlierInputsIsDroppedAndTheFirstKept) {
    const std::vector<example> kept = sut.deduplicate(
        {make_example({true, false}, false), make_example({false, false}, true), make_example({true, false}, false)});
    EXPECT_EQ(kept, (std::vector<example>{make_example({true, false}, false), make_example({false, false}, true)}));
}

TEST_F(ExampleDeduplicatorTest, OutputsPlayNoPartInWhetherInputsRepeat) {
    const std::vector<example> kept =
        sut.deduplicate({make_example({true, false}, true), make_example({true, false}, false)});
    EXPECT_EQ(kept, (std::vector<example>{make_example({true, false}, true)}));
}

TEST_F(ExampleDeduplicatorTest, ExamplesWithNoInputsAllRepeatTheFirst) {
    const std::vector<example> kept = sut.deduplicate({make_example({}, false), make_example({}, true)});
    EXPECT_EQ(kept, (std::vector<example>{make_example({}, false)}));
}

TEST_F(ExampleDeduplicatorTest, NoExamplesGiveNone) {
    EXPECT_TRUE(sut.deduplicate({}).empty());
}
