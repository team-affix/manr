#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_synthesizer.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const std::vector<example>&));
};
struct MockCollectCandidates {
    MOCK_METHOD(definitions_t, collect_candidates, (const function_signature&, const std::vector<example>&));
};
struct MockTransposeExamples {
    MOCK_METHOD(example_columns, transpose_examples, (const std::vector<example>&), (const));
};
struct MockFitColumns {
    MOCK_METHOD(std::optional<record>, fit_columns, (const function_definition&, const example_columns&, size_t&));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&));
};
struct MockReadTerms {
    MOCK_METHOD(std::vector<term>, read_terms, (const expression&));
};
struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};

// Candidates over two inputs: `big` (size 5, read as param 0), `small` (size 2, read as param 1), `tied` (size 2,
// read as param 0) and `primitive` (no expression). A candidate fits every row unless it is in `unfit`. The
// deduplicator gives its rows back; the collector gives `collected`. The transposer gives, by default, columns of as
// many rows as it is handed with their outputs and no input bits (enough to tell row sets apart). The roots written
// are kept as the params they read, in `written_roots`.
struct ModelSynthesizerTest : public ::testing::Test {
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockTransposeExamples> transpose_examples;
    NiceMock<MockFitColumns> fit_columns;
    NiceMock<MockCountSize> count_size;
    NiceMock<MockReadTerms> read_terms;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    model_synthesizer<NiceMock<MockDeduplicate>, NiceMock<MockCollectCandidates>, NiceMock<MockTransposeExamples>,
                      NiceMock<MockFitColumns>, NiceMock<MockCountSize>, NiceMock<MockReadTerms>,
                      NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>>
        sut{deduplicate, collect_candidates, transpose_examples, fit_columns,
            count_size,  read_terms,         write_terms,        make_definition};

    std::shared_ptr<const function_definition> big = make_candidate("big");
    std::shared_ptr<const function_definition> small = make_candidate("small");
    std::shared_ptr<const function_definition> tied = make_candidate("tied");
    std::shared_ptr<const function_definition> primitive = std::make_shared<const function_definition>(
        function_definition{.name = "primitive", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> written =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> model = std::make_shared<const function_definition>(
        function_definition{.name = "model", .parameter_count = 2, .callable = {}, .expression = written});

    std::vector<sample> samples{sample{.inputs = {true, false}, .outputs = {true}},
                                sample{.inputs = {false, true}, .outputs = {false}}};
    definitions_t collected;
    std::set<const function_definition*> unfit;
    std::vector<size_t> written_roots;

    static std::shared_ptr<const function_definition> make_candidate(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .parameter_count = 2,
            .callable = {},
            .expression = std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}})});
    }

    void SetUp() override {
        collected = {big, small};
        ON_CALL(deduplicate, deduplicate(_)).WillByDefault([](const std::vector<example>& rows) { return rows; });
        ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault([this](const function_signature&,
                                                                                   const std::vector<example>&) {
            return collected;
        });
        ON_CALL(transpose_examples, transpose_examples(_)).WillByDefault([](const std::vector<example>& rows) {
            std::vector<bool> output;
            for (const example& row : rows)
                output.push_back(row.output);
            return example_columns{.inputs = columns{.row_count = rows.size(), .bits = {}},
                                   .output = bit_column::pack(output)};
        });
        ON_CALL(fit_columns, fit_columns(_, _, _))
            .WillByDefault([this](const function_definition& fitted, const example_columns& seen, size_t&) {
                if (unfit.contains(&fitted)) return std::optional<record>();
                return std::optional<record>(record{.outputs = seen.output, .steps = 1, .evaluations = {}});
            });
        ON_CALL(count_size, count_size(_)).WillByDefault([this](expression& counted) -> size_t {
            return &counted == big->expression.get() ? 5 : 2;
        });
        ON_CALL(read_terms, read_terms(_)).WillByDefault([this](const expression& read) {
            const size_t index = &read == small->expression.get() ? 1 : 0;
            return std::vector<term>{term{.content = term::param{.index = index}}};
        });
        ON_CALL(write_terms, write_terms(_, _)).WillByDefault([this](size_t, const std::vector<term>& roots) {
            for (const term& root : roots)
                written_roots.push_back(std::get<term::param>(root.content).index);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(model));
    }
};

}

TEST_F(ModelSynthesizerTest, NoSamplesSynthesizeNoModel) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize_model({}, 100), nullptr);
}

TEST_F(ModelSynthesizerTest, TheModelIsMadeFromTheRootsWrittenOverTheInputs) {
    EXPECT_CALL(write_terms, write_terms(2, _));
    EXPECT_CALL(make_definition, make_definition(std::string("model"), written)).WillOnce(Return(model));
    EXPECT_EQ(sut.synthesize_model(samples, 100), model);
}

TEST_F(ModelSynthesizerTest, TheSmallestCandidateThatFitsIsKept) {
    sut.synthesize_model(samples, 100);
    EXPECT_EQ(written_roots, (std::vector<size_t>{1}));
}

TEST_F(ModelSynthesizerTest, ASmallerCandidateThatFailsARowLosesToALargerThatFits) {
    unfit.insert(small.get());
    sut.synthesize_model(samples, 100);
    EXPECT_EQ(written_roots, (std::vector<size_t>{0}));
}

TEST_F(ModelSynthesizerTest, OfCandidatesOfOneSizeTheFirstThatFitsIsKept) {
    collected = {small, tied};
    EXPECT_CALL(fit_columns, fit_columns(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(fit_columns, fit_columns(Ref(*tied), _, _)).Times(0);
    sut.synthesize_model(samples, 100);
    EXPECT_EQ(written_roots, (std::vector<size_t>{1}));
}

TEST_F(ModelSynthesizerTest, ACandidateNoSmallerThanTheOneKeptIsNotFitted) {
    collected = {small, big};
    EXPECT_CALL(fit_columns, fit_columns(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(fit_columns, fit_columns(Ref(*big), _, _)).Times(0);
    sut.synthesize_model(samples, 100);
}

TEST_F(ModelSynthesizerTest, ACandidateWithNoExpressionIsPassedOver) {
    collected = {primitive, big};
    EXPECT_CALL(fit_columns, fit_columns(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(fit_columns, fit_columns(Ref(*primitive), _, _)).Times(0);
    sut.synthesize_model(samples, 100);
    EXPECT_EQ(written_roots, (std::vector<size_t>{0}));
}

TEST_F(ModelSynthesizerTest, ABitNoCandidateFitsMeansNoModel) {
    unfit = {big.get(), small.get()};
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize_model(samples, 100), nullptr);
}

TEST_F(ModelSynthesizerTest, ABitWithNoCandidateMeansNoModel) {
    collected = {};
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize_model(samples, 100), nullptr);
}

TEST_F(ModelSynthesizerTest, CandidatesAreCollectedOverTheInputsFromTheDeduplicatedRowsOfTheBit) {
    const std::vector<sample> repeated{sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {true, false}, .outputs = {true}}};
    const std::vector<example> rows{example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {true, false}, .output = true}};
    const std::vector<example> kept{example{.inputs = {true, false}, .output = true}};
    EXPECT_CALL(deduplicate, deduplicate(Eq(rows))).WillOnce(Return(kept));
    EXPECT_CALL(collect_candidates, collect_candidates(function_signature{.parameter_count = 2}, Eq(kept)))
        .WillOnce(Return(definitions_t{small}));
    sut.synthesize_model(repeated, 100);
}

TEST_F(ModelSynthesizerTest, EveryRowIsTransposedNotOnlyTheDeduplicatedOnes) {
    const std::vector<sample> repeated{sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {false, false}, .outputs = {false}}};
    const std::vector<example> rows{example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {false, false}, .output = false}};
    ON_CALL(deduplicate, deduplicate(_)).WillByDefault(Return(std::vector<example>{rows.front()}));
    EXPECT_CALL(transpose_examples, transpose_examples(Eq(rows))).Times(1);
    sut.synthesize_model(repeated, 100);
}

TEST_F(ModelSynthesizerTest, EachCandidateIsFittedOnceOnEveryRowAsTransposed) {
    const std::vector<sample> repeated{sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {false, false}, .outputs = {false}}};
    const example_columns transposed{
        .inputs = columns{.row_count = 3,
                          .bits = {bit_column::pack({true, true, false}), bit_column::pack({false, false, false})}},
        .output = bit_column::pack({true, true, false})};
    ON_CALL(deduplicate, deduplicate(_)).WillByDefault(Return(std::vector<example>{}));
    ON_CALL(transpose_examples, transpose_examples(_)).WillByDefault(Return(transposed));
    collected = {big, small};
    EXPECT_CALL(fit_columns, fit_columns(Ref(*big), Eq(transposed), _)).Times(1);
    EXPECT_CALL(fit_columns, fit_columns(Ref(*small), Eq(transposed), _)).Times(1);
    sut.synthesize_model(repeated, 100);
}

TEST_F(ModelSynthesizerTest, ACandidateThatFitsOnlyTheDeduplicatedRowsIsNotKept) {
    // The fitter refuses `small` on the three rows transposed, though the collector saw only one.
    const std::vector<sample> repeated{sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {true, false}, .outputs = {true}},
                                       sample{.inputs = {false, false}, .outputs = {false}}};
    ON_CALL(deduplicate, deduplicate(_))
        .WillByDefault(Return(std::vector<example>{example{.inputs = {true, false}, .output = true}}));
    ON_CALL(fit_columns, fit_columns(_, _, _))
        .WillByDefault([this](const function_definition& fitted, const example_columns& seen, size_t&) {
            const bool fits = &fitted == big.get() || seen.inputs.row_count == 1;
            if (!fits) return std::optional<record>();
            return std::optional<record>(record{.outputs = seen.output, .steps = 1, .evaluations = {}});
        });
    sut.synthesize_model(repeated, 100);
    EXPECT_EQ(written_roots, (std::vector<size_t>{0}));
}

TEST_F(ModelSynthesizerTest, EachCandidateIsFittedWithTheWholeBudgetPerRow) {
    collected = {big, small};
    std::vector<size_t> handed;
    ON_CALL(fit_columns, fit_columns(_, _, _))
        .WillByDefault([&handed](const function_definition&, const example_columns& seen, size_t& remaining_steps) {
            handed.push_back(remaining_steps);
            remaining_steps -= 3;
            return std::optional<record>(record{.outputs = seen.output, .steps = 3, .evaluations = {}});
        });
    sut.synthesize_model(samples, 10);
    EXPECT_EQ(handed, (std::vector<size_t>{10, 10}));
}

TEST_F(ModelSynthesizerTest, EachOutputBitIsSynthesizedFromItsOwnRowsAndItsRootKeptInOutputOrder) {
    const std::vector<sample> two_bits{sample{.inputs = {true, false}, .outputs = {false, true}},
                                       sample{.inputs = {false, true}, .outputs = {false, true}}};
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault([this](const function_signature&, const std::vector<example>& rows) {
            return rows.front().output ? definitions_t{small} : definitions_t{big};
        });
    EXPECT_CALL(deduplicate, deduplicate(_)).Times(2).WillRepeatedly([](const std::vector<example>& rows) {
        return rows;
    });
    sut.synthesize_model(two_bits, 100);
    EXPECT_EQ(written_roots, (std::vector<size_t>{0, 1}));
}

TEST_F(ModelSynthesizerTest, EachOutputBitIsTransposedFromItsOwnRows) {
    const std::vector<sample> two_bits{sample{.inputs = {true, false}, .outputs = {false, true}},
                                       sample{.inputs = {false, true}, .outputs = {true, true}}};
    ::testing::InSequence order;
    EXPECT_CALL(transpose_examples,
                transpose_examples(Eq(std::vector<example>{example{.inputs = {true, false}, .output = false},
                                                           example{.inputs = {false, true}, .output = true}})));
    EXPECT_CALL(transpose_examples,
                transpose_examples(Eq(std::vector<example>{example{.inputs = {true, false}, .output = true},
                                                           example{.inputs = {false, true}, .output = true}})));
    sut.synthesize_model(two_bits, 100);
}

TEST_F(ModelSynthesizerTest, OneBitWithNoFittingCandidateMeansNoModelEvenWhenOthersHaveOne) {
    const std::vector<sample> two_bits{sample{.inputs = {true, false}, .outputs = {false, true}}};
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault([this](const function_signature&, const std::vector<example>& rows) {
            return rows.front().output ? definitions_t{} : definitions_t{big};
        });
    EXPECT_EQ(sut.synthesize_model(two_bits, 100), nullptr);
}
