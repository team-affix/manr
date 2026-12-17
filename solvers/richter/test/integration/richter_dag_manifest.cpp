#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <unordered_set>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "synthesizers/boolean_helper_synthesizer.hpp"
#include "value_objects/richter_dag_manifest.hpp"

namespace {

// The shared-syntax manifest's own constituents driven move by move on adders and a multiplier, and after every move
// everything the writes keep is rebuilt from scratch and compared: the lists of contents, nodes and usages against a
// fresh index, the model against the rule that no two nodes have the same content and that every node is reached
// from a root, and the trace against a fresh evaluation, record for record and step total for step total.
struct RichterDagManifestIntegrationTest : public ::testing::Test {
    static richter_dag_settings make_settings(uint64_t seed, size_t all_usages_permille) {
        return richter_dag_settings{.richter = {.seed = seed,
                                                .law_permille = 0,
                                                .growing_law_permille = 0,
                                                .helper_permille = 0,
                                                .temperature = 2.0,
                                                .max_enumerated = k_boolean_default_max_candidates,
                                                .max_enumerated_size = k_boolean_default_max_size,
                                                .max_fits = k_boolean_default_max_fits,
                                                .max_wirings = k_boolean_default_max_wirings,
                                                .random_terms = k_boolean_default_random_terms,
                                                .random_term_children_permille = 500,
                                                .cut_max_root_weight = 16,
                                                .cut_whole_subtree_permille = 50,
                                                .cut_stop_permille = 500,
                                                .cut_child_mean_permille = 1500,
                                                .cut_max_depth = 6},
                                    .all_usages_permille = all_usages_permille};
    }

    static std::vector<bool> make_inputs(uint64_t bits, size_t input_count) {
        std::vector<bool> inputs;
        for (size_t index = 0; index < input_count; ++index)
            inputs.push_back(((bits >> index) & 1) != 0);
        return inputs;
    }

    // Two `width`-bit numbers from a fixed generator, and their sum or product, lowest bit first.
    static std::vector<sample> make_arithmetic(size_t width, size_t count, bool multiplying) {
        std::vector<sample> samples;
        uint64_t state = 12345;
        for (size_t row = 0; row < count; ++row) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            const uint64_t left = (state >> 20) & ((uint64_t{1} << width) - 1);
            const uint64_t right = (state >> 40) & ((uint64_t{1} << width) - 1);
            const uint64_t result = multiplying ? left * right : left + right;
            std::vector<bool> inputs = make_inputs(left, width);
            const std::vector<bool> high = make_inputs(right, width);
            inputs.insert(inputs.end(), high.begin(), high.end());
            samples.push_back(
                sample{.inputs = inputs, .outputs = make_inputs(result, multiplying ? 2 * width : width + 1)});
        }
        return samples;
    }

    static void expect_store_is_fresh(const richter_dag_manifest& manifest, expression& model) {
        dag_syntax_store fresh;
        richter_dag_manifest::model_indexer_t indexer(fresh, fresh, fresh);
        indexer.index_model(model);
        const dag_syntax_store& kept = manifest.syntax_store_;
        ASSERT_EQ(kept.get_node_count(), model.nodes.size());
        for (const auto& [id, held] : model.nodes) {
            ASSERT_EQ(kept.find_node(&model, held), std::optional<node_id>(id)) << "node " << id;
            ASSERT_EQ(kept.get_usages(id), fresh.get_usages(id)) << "node " << id;
            ASSERT_FALSE(kept.get_usages(id).empty()) << "node " << id;
        }
        std::set<node> contents;
        for (const auto& [id, held] : model.nodes)
            ASSERT_TRUE(contents.insert(held).second) << "node " << id << " shares its content";
        std::unordered_set<node_id> reached;
        std::vector<node_id> pending(model.roots.begin(), model.roots.end());
        while (!pending.empty()) {
            const node_id id = pending.back();
            pending.pop_back();
            if (!reached.insert(id).second) continue;
            const node::call* const call = std::get_if<node::call>(&model.nodes.at(id).content);
            if (call != nullptr) pending.insert(pending.end(), call->children.begin(), call->children.end());
        }
        EXPECT_EQ(reached.size(), model.nodes.size());
    }

    static void expect_trace_is_fresh(richter_dag_manifest& manifest, const function_definition& model,
                                      const std::vector<sample>& samples) {
        trace fresh;
        richter_dag_manifest::model_tracer_t tracer(manifest.sample_transposer_, manifest.sample_fitter_, fresh,
                                                    fresh);
        ASSERT_TRUE(tracer.trace_model(model, samples, manifest.trace_.get_budget()));
        trace& kept = manifest.trace_;
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
        for (size_t index = 0; index < fresh.get_records().size(); ++index) {
            const record& kept_root = manifest.trace_.get_records()[index];
            const record& fresh_root = fresh.get_records()[index];
            EXPECT_EQ(kept.get_steps(kept_root), manifest.step_counter_.count_steps(kept_root));
            EXPECT_EQ(kept.get_steps(kept_root), fresh.get_steps(fresh_root));
            ASSERT_EQ(kept_root.evaluations.size(), 1u);
            const evaluation& kept_evaluation = *kept_root.evaluations.front();
            const evaluation& fresh_evaluation = *fresh_root.evaluations.front();
            EXPECT_EQ(kept_evaluation.owners, fresh_evaluation.owners);
            ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
            for (const auto& [id, fresh_record] : fresh_evaluation.records) {
                const record& kept_record = kept_evaluation.records.at(id);
                ASSERT_EQ(kept_record.outputs, fresh_record.outputs) << "node " << id;
                ASSERT_EQ(kept_record.steps, fresh_record.steps) << "node " << id;
                ASSERT_EQ(kept_record.evaluations.size(), fresh_record.evaluations.size()) << "node " << id;
            }
        }
    }

    // A model over two input bits built node by node, traced on all four rows (its outputs being what it gives) and
    // listed, ready for hand-made cuts.
    struct built_model {
        std::unique_ptr<richter_dag_manifest> manifest;
        std::shared_ptr<expression> e;
        std::shared_ptr<const function_definition> definition;
        std::vector<sample> samples;
    };

    static built_model make_model() {
        built_model built{.manifest = std::make_unique<richter_dag_manifest>(make_settings(1, 500)),
                          .e = std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}}),
                          .definition = nullptr,
                          .samples = {}};
        return built;
    }

    static node_id add_param(built_model& built, size_t index) {
        const node_id id = built.manifest->id_maker_.make_id();
        built.e->nodes.emplace(id, node{.content = node::param{.index = index}});
        return id;
    }

    static node_id add_call(built_model& built, const std::shared_ptr<const function_definition>& definition,
                            std::vector<node_id> children) {
        const node_id id = built.manifest->id_maker_.make_id();
        built.e->nodes.emplace(id, node{.content = node::call{.definition = definition, .children = children}});
        return id;
    }

    static void finish_model(built_model& built) {
        richter_dag_manifest& manifest = *built.manifest;
        built.definition = manifest.definition_maker_.make_definition("model", built.e);
        for (uint64_t bits = 0; bits < 4; ++bits) {
            size_t remaining_steps = k_core_default_budget;
            const std::vector<bool> inputs = make_inputs(bits, 2);
            const std::unique_ptr<evaluation> evaluated = manifest.tracing_evaluator_.evaluate(
                built.e, columns{.row_count = 1, .bits = {{inputs[0]}, {inputs[1]}}}, remaining_steps);
            std::vector<bool> outputs;
            for (const node_id root : built.e->roots)
                outputs.push_back(evaluated->records.at(root).outputs.front());
            built.samples.push_back(sample{.inputs = inputs, .outputs = outputs});
        }
        ASSERT_TRUE(manifest.model_tracer_.trace_model(*built.definition, built.samples, k_core_default_budget));
        manifest.model_indexer_.index_model(*built.e);
        manifest.vocabulary_store_.set_definitions(manifest.primitives_);
        expect_store_is_fresh(manifest, *built.e);
    }

    // A candidate taking `parameter_count` bits whose body is the given nodes, built the same way.
    static std::shared_ptr<const function_definition> make_candidate(built_model& built, size_t parameter_count,
                                                                     const std::shared_ptr<expression>& body) {
        body->parameter_count = parameter_count;
        return built.manifest->definition_maker_.make_definition("candidate", body);
    }

    // Writes a candidate in place of some usages of a cut's root, and checks the plan's gain, the size after, and
    // that everything kept is fresh.
    static void write_candidate(built_model& built, const cut& written, const std::vector<dag_usage>& usages,
                                const std::shared_ptr<const function_definition>& candidate, long long planned_gain,
                                size_t size_after) {
        richter_dag_manifest& manifest = *built.manifest;
        const traced_cut traced = manifest.cut_reader_.read_cut(written);
        const std::optional<dag_write_plan> planned = manifest.write_planner_.plan_write(traced, usages, *candidate);
        ASSERT_TRUE(planned.has_value());
        EXPECT_EQ(static_cast<long long>(planned.value().freed.size()) - static_cast<long long>(planned.value().added),
                  planned_gain);
        const size_t size_before = built.e->nodes.size();
        ASSERT_TRUE(manifest.candidate_writer_.try_write_candidate(traced, usages, candidate));
        EXPECT_EQ(built.e->nodes.size(), size_after);
        EXPECT_GE(static_cast<long long>(size_before) - static_cast<long long>(size_after), planned_gain);
        expect_store_is_fresh(manifest, *built.e);
        expect_trace_is_fresh(manifest, *built.definition, built.samples);
    }

    // Starts a model and makes `moves` cut replacements, checking everything after each. Returns how many changed it.
    static size_t check_moves(const std::vector<sample>& samples, const richter_dag_settings& settings, size_t moves) {
        richter_dag_manifest manifest(settings);
        const std::shared_ptr<const function_definition> model =
            manifest.model_synthesizer_.synthesize_model(samples, k_core_default_budget);
        EXPECT_NE(model, nullptr);
        if (model == nullptr) return 0;
        EXPECT_TRUE(manifest.model_tracer_.trace_model(*model, samples, k_core_default_budget));
        expression& searched = *model->expression;
        manifest.model_indexer_.index_model(searched);
        manifest.vocabulary_store_.set_definitions(manifest.primitives_);
        expect_store_is_fresh(manifest, searched);
        size_t changes = 0;
        for (size_t move = 0; move < moves; ++move) {
            changes += manifest.synthesis_perturber_.perturb_synthesis(searched) ? 1 : 0;
            expect_store_is_fresh(manifest, searched);
            expect_trace_is_fresh(manifest, *model, samples);
            if (::testing::Test::HasFailure()) {
                ADD_FAILURE() << "after move " << move;
                return changes;
            }
        }
        return changes;
    }
};

}

TEST_F(RichterDagManifestIntegrationTest, KeepsEveryListAndTheTraceFreshOnAThreeBitAdderTakingEveryUsage) {
    EXPECT_GT(check_moves(make_arithmetic(3, 64, false), make_settings(3, 1000), 400), 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEveryListAndTheTraceFreshOnAThreeBitAdderTakingOneUsage) {
    EXPECT_GT(check_moves(make_arithmetic(3, 64, false), make_settings(5, 0), 400), 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEveryListAndTheTraceFreshOnAFourBitMultiplier) {
    EXPECT_GT(check_moves(make_arithmetic(4, 120, true), make_settings(11, 500), 400), 0u);
}

TEST_F(RichterDagManifestIntegrationTest, AStartModelSharesEqualSyntaxAcrossOutputBits) {
    richter_dag_manifest manifest(make_settings(1, 500));
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    const std::shared_ptr<const function_definition> model =
        manifest.model_synthesizer_.synthesize_model(samples, k_core_default_budget);
    ASSERT_NE(model, nullptr);
    manifest.model_indexer_.index_model(*model->expression);
    expect_store_is_fresh(manifest, *model->expression);
}

// y0 = or(not(and(x0, x1)), x0) and y1 = or(not(and(x1, x0)), x0): writing and(x0, x1) in place of the second `and`
// makes the second `not` equal to the first, so it merges into it, and then so does the second `or`; both outputs
// read one node. The plan counts the `and` alone.
TEST_F(RichterDagManifestIntegrationTest, AParentMadeEqualToAnotherNodeMergesIntoItAndSoOnUpwards) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id first = add_call(built, manifest.and_definition_, {x0, x1});
    const node_id second = add_call(built, manifest.and_definition_, {x1, x0});
    const node_id first_not = add_call(built, manifest.not_definition_, {first});
    const node_id first_or = add_call(built, manifest.or_definition_, {first_not, x0});
    const node_id second_not = add_call(built, manifest.not_definition_, {second});
    built.e->roots = {first_or, add_call(built, manifest.or_definition_, {second_not, x0})};
    finish_model(built);
    ASSERT_EQ(built.e->nodes.size(), 8u);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->nodes.emplace(2, node{.content = node::param{.index = 1}});
    body->nodes.emplace(3, node{.content = node::call{.definition = manifest.and_definition_, .children = {1, 2}}});
    body->roots = {3};
    write_candidate(built, cut{.expression = built.e.get(), .root = second, .frontier = {}},
                    {dag_usage{.parent = second_not, .slot = 0}}, make_candidate(built, 2, body), 1, 5);
    EXPECT_EQ(built.e->roots[0], built.e->roots[1]);
    EXPECT_EQ(built.e->roots[0], first_or);
}

// y0 = and(x0, x0): its cut, with no frontier, is replaced by its first param, x0 itself, read twice by the `and`.
TEST_F(RichterDagManifestIntegrationTest, AProjectionOntoANodeReadTwiceFreesTheReaderOnce) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x0});
    built.e->roots = {both};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->roots = {1};
    write_candidate(built, cut{.expression = built.e.get(), .root = both, .frontier = {}},
                    {dag_usage{.parent = std::nullopt, .slot = 0}}, make_candidate(built, 2, body), 1, 1);
    EXPECT_EQ(built.e->roots[0], x0);
}

// s = xor(x0, x1) is read by y0 = and(s, x0) and y1 = or(s, x1); writing xor(x1, x0) in place of y1's usage alone
// leaves s to y0, so the model grows by the new `xor`.
TEST_F(RichterDagManifestIntegrationTest, OneUsageOfASharedNodeIsReplacedAndTheOthersKeepIt) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id shared = add_call(built, manifest.xor_definition_, {x0, x1});
    const node_id reader = add_call(built, manifest.or_definition_, {shared, x1});
    built.e->roots = {add_call(built, manifest.and_definition_, {shared, x0}), reader};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 1}});
    body->nodes.emplace(2, node{.content = node::param{.index = 0}});
    body->nodes.emplace(3, node{.content = node::call{.definition = manifest.xor_definition_, .children = {1, 2}}});
    body->roots = {3};
    write_candidate(built, cut{.expression = built.e.get(), .root = shared, .frontier = {x0, x1}},
                    {dag_usage{.parent = reader, .slot = 0}}, make_candidate(built, 2, body), -1, 6);
    EXPECT_TRUE(built.e->nodes.contains(shared));
}

// y0 = not(x0), which never reads x1: a candidate of both arguments, and(not(x0), or(x1, not(x1))), brings a new
// param node for x1, whose record is the argument's column, and its two equal `not(x0)` occurrences are one node.
TEST_F(RichterDagManifestIntegrationTest, ACandidateBringsAParamTheModelLackedAndItsEqualNodesAreOne) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id negated = add_call(built, manifest.not_definition_, {x0});
    built.e->roots = {negated};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->nodes.emplace(2, node{.content = node::call{.definition = manifest.not_definition_, .children = {1}}});
    body->nodes.emplace(3, node{.content = node::param{.index = 0}});
    body->nodes.emplace(4, node{.content = node::call{.definition = manifest.not_definition_, .children = {3}}});
    body->nodes.emplace(5, node{.content = node::param{.index = 1}});
    body->nodes.emplace(6, node{.content = node::param{.index = 1}});
    body->nodes.emplace(7, node{.content = node::call{.definition = manifest.not_definition_, .children = {6}}});
    body->nodes.emplace(8, node{.content = node::call{.definition = manifest.or_definition_, .children = {5, 7}}});
    body->nodes.emplace(9, node{.content = node::call{.definition = manifest.and_definition_, .children = {4, 8}}});
    body->roots = {9};
    write_candidate(built, cut{.expression = built.e.get(), .root = negated, .frontier = {}},
                    {dag_usage{.parent = std::nullopt, .slot = 0}}, make_candidate(built, 2, body), -4, 6);
}

// A candidate whose root is the cut's own root changes nothing, so it is no plan.
TEST_F(RichterDagManifestIntegrationTest, ACandidateThatIsTheCutsRootIsNoPlan) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x1});
    built.e->roots = {both};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->nodes.emplace(2, node{.content = node::param{.index = 1}});
    body->nodes.emplace(3, node{.content = node::call{.definition = manifest.and_definition_, .children = {1, 2}}});
    body->roots = {3};
    const traced_cut traced = manifest.cut_reader_.read_cut(cut{.expression = built.e.get(), .root = both,
                                                                .frontier = {x0, x1}});
    const std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    EXPECT_FALSE(manifest.write_planner_.plan_write(traced, usages, *make_candidate(built, 2, body)).has_value());
}

// r = and(x1, x1) is read by not(r) and by p = and(not(r), r); y0 = p and y1 = and(not(x1), x1). Every usage of r
// becomes x1: not(r) merges into not(x1), which changes p a second time, after its first change, and p then merges
// into y1's node; both outputs read one node.
TEST_F(RichterDagManifestIntegrationTest, AMergeThroughAParentChangedTwiceKeepsEverythingFresh) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x1 = add_param(built, 1);
    const node_id twice = add_call(built, manifest.and_definition_, {x1, x1});
    const node_id negated = add_call(built, manifest.not_definition_, {x1});
    const node_id negated_twice = add_call(built, manifest.not_definition_, {twice});
    const node_id first = add_call(built, manifest.and_definition_, {negated_twice, twice});
    const node_id second = add_call(built, manifest.and_definition_, {negated, x1});
    built.e->roots = {first, second};
    finish_model(built);
    ASSERT_EQ(built.e->nodes.size(), 6u);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 1}});
    body->roots = {1};
    write_candidate(built, cut{.expression = built.e.get(), .root = twice, .frontier = {}},
                    {dag_usage{.parent = negated_twice, .slot = 0}, dag_usage{.parent = first, .slot = 1}},
                    make_candidate(built, 2, body), 1, 3);
    EXPECT_EQ(built.e->roots, (std::vector<node_id>{second, second}));
}
