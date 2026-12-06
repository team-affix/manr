#include <any>
#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cut_row_reader.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

// The registry only builds inputs. The cut covers nodes 10 (root) and 11 of `cut_body`, with edges 12 and 13.
struct CutRowReaderTest : public ::testing::Test {
    invocation_registry registry;
    cut_row_reader sut;
    std::shared_ptr<body> cut_body = std::make_shared<body>(std::vector<const type*>{});
    std::shared_ptr<body> other_body = std::make_shared<body>(std::vector<const type*>{});
    cut read{.body = cut_body.get(), .root = 10, .frontier = {12, 13}};
    cut_region region{.interior = {10, 11}, .edges = {12, 13}, .reads_arguments = false};

    owned_t make_row(std::shared_ptr<body> callee, int offset) {
        owned_t made = registry.make_invocation(std::move(callee), {std::any(offset + 1), std::any(offset + 2)});
        made->place_record(10, record{.output = offset + 10, .steps = 3, .subcalls = {}});
        made->place_record(11, record{.output = offset + 11, .steps = 4, .subcalls = {}});
        made->place_record(12, record{.output = offset + 12, .steps = 50, .subcalls = {}});
        made->place_record(13, record{.output = offset + 13, .steps = 60, .subcalls = {}});
        return made;
    }
};

}

TEST_F(CutRowReaderTest, ARowSeesTheEdgesOutputsAndGivesTheRootsOutput) {
    const owned_t row = make_row(cut_body, 100);
    const std::vector<cut_row> rows = sut.read_rows(read, region, {row.get()});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].row, row.get());
    ASSERT_EQ(rows[0].seen.inputs.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(rows[0].seen.inputs[0]), 112);
    EXPECT_EQ(std::any_cast<int>(rows[0].seen.inputs[1]), 113);
    EXPECT_EQ(std::any_cast<int>(rows[0].seen.output), 110);
}

TEST_F(CutRowReaderTest, ACutThatReadsArgumentsSeesThemAfterTheEdges) {
    region.reads_arguments = true;
    const owned_t row = make_row(cut_body, 100);
    const std::vector<cut_row> rows = sut.read_rows(read, region, {row.get()});
    ASSERT_EQ(rows[0].seen.inputs.size(), 4u);
    EXPECT_EQ(std::any_cast<int>(rows[0].seen.inputs[1]), 113);
    EXPECT_EQ(std::any_cast<int>(rows[0].seen.inputs[2]), 101);
    EXPECT_EQ(std::any_cast<int>(rows[0].seen.inputs[3]), 102);
}

TEST_F(CutRowReaderTest, TheFreedStepsAreTheInteriorsAlone) {
    const owned_t row = make_row(cut_body, 100);
    EXPECT_EQ(sut.read_rows(read, region, {row.get()})[0].freed_steps, 7u);
}

TEST_F(CutRowReaderTest, ARowWithNoCallerIsItsOwnRoot) {
    const owned_t row = make_row(cut_body, 100);
    EXPECT_EQ(sut.read_rows(read, region, {row.get()})[0].root, row.get());
}

TEST_F(CutRowReaderTest, TheRootIsTheTopOfTheCallsThatLedToTheRow) {
    owned_t top = registry.make_invocation(other_body, {});
    owned_t middle = registry.make_invocation(other_body, {});
    owned_t row = make_row(cut_body, 100);
    invocation* const row_address = row.get();
    middle->place_record(20, record{.output = {}, .steps = 0, .subcalls = {}});
    middle->attach_subcall(20, std::move(row));
    top->place_record(21, record{.output = {}, .steps = 0, .subcalls = {}});
    top->attach_subcall(21, std::move(middle));
    const std::vector<cut_row> rows = sut.read_rows(read, region, {row_address});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].root, top.get());
}

TEST_F(CutRowReaderTest, ARowMadeByTheCutsInteriorInAnotherRowIsSkipped) {
    owned_t outer = make_row(cut_body, 100);
    owned_t inner = make_row(cut_body, 200);
    invocation* const inner_address = inner.get();
    outer->attach_subcall(11, std::move(inner));
    const std::vector<cut_row> rows = sut.read_rows(read, region, {outer.get(), inner_address});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].row, outer.get());
}

TEST_F(CutRowReaderTest, ARowMadeFarBelowTheCutsInteriorIsSkipped) {
    owned_t outer = make_row(cut_body, 100);
    owned_t middle = registry.make_invocation(other_body, {});
    owned_t inner = make_row(cut_body, 200);
    invocation* const inner_address = inner.get();
    middle->place_record(20, record{.output = {}, .steps = 0, .subcalls = {}});
    middle->attach_subcall(20, std::move(inner));
    outer->attach_subcall(10, std::move(middle));
    EXPECT_EQ(sut.read_rows(read, region, {outer.get(), inner_address}).size(), 1u);
}

TEST_F(CutRowReaderTest, ARowMadeUnderAnEdgeOfAnotherRowIsKept) {
    owned_t outer = make_row(cut_body, 100);
    owned_t inner = make_row(cut_body, 200);
    invocation* const inner_address = inner.get();
    outer->attach_subcall(12, std::move(inner));
    const std::vector<cut_row> rows = sut.read_rows(read, region, {outer.get(), inner_address});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[1].row, inner_address);
    EXPECT_EQ(rows[1].root, outer.get());
}

TEST_F(CutRowReaderTest, NoInvocationsGiveNoRows) {
    EXPECT_TRUE(sut.read_rows(read, region, {}).empty());
}
