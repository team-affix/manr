#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "synthesizers/boolean_helper_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/richter_benioff_manifest.hpp"

namespace {

// Benioff's search on adders, one model moved on that may go back to a checkpoint: after every few moves, going back
// among them, everything the writes keep is rebuilt from scratch and compared; a checkpoint restored is the model it
// was kept as, and stays so; two searches of the same settings search alike; and the best model kept is the smallest
// seen.
struct RichterBenioffManifestIntegrationTest : public ::testing::Test {
    static richter_benioff_settings make_settings(uint64_t seed, size_t interval) {
        return richter_benioff_settings{
            .dag = {.richter = {.seed = seed,
                                .law_permille = 150,
                                .growing_law_permille = 200,
                                .helper_permille = 100,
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
                                .cut_max_depth = 6,
                                .budget = k_core_default_budget},
                    .merge_permille = 100},
            .reuse_permille = k_core_default_reuse_permille,
            .wire_temperature = 2.0,
            .checkpoint_interval = interval,
            .checkpoint_capacity = 3,
            .backtrack_tolerance = 2,
            .partner_samples = 20};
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

    // The expressions the model reaches, the model first, each once.
    static std::vector<expression*> find_reached(expression& model) {
        std::vector<expression*> reached{&model};
        for (size_t index = 0; index < reached.size(); ++index) {
            for (const auto& [id, held] : reached[index]->nodes) {
                const node::call* const call = std::get_if<node::call>(&held.content);
                if (call == nullptr || call->definition->expression == nullptr) continue;
                expression* const callee = call->definition->expression.get();
                if (std::find(reached.begin(), reached.end(), callee) == reached.end()) reached.push_back(callee);
            }
        }
        return reached;
    }

    // Whether some node reaches itself: a walk down from every node, each node finished once, meeting a node still
    // open on its own path.
    static bool has_cycle(const expression& e) {
        std::map<node_id, bool> finished;
        for (const auto& [start, held] : e.nodes) {
            if (finished.contains(start)) continue;
            std::vector<std::pair<node_id, size_t>> path{{start, 0}};
            finished.emplace(start, false);
            while (!path.empty()) {
                auto& [id, next] = path.back();
                const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
                if (call == nullptr || next == call->children.size()) {
                    finished[id] = true;
                    path.pop_back();
                    continue;
                }
                const node_id child = call->children[next++];
                const auto seen = finished.find(child);
                if (seen != finished.end() && !seen->second) return true;
                if (seen != finished.end()) continue;
                finished.emplace(child, false);
                path.emplace_back(child, 0);
            }
        }
        return false;
    }

    // Everything the writes keep against a fresh index of what the model reaches: each expression's nodes and usages,
    // every expression's callers, the calls, the helpers and the model's keyed columns; and the syntax against the
    // rules that it has no cycle and that every node is reached from a root.
    static void expect_store_is_fresh(richter_dag_manifest& manifest, expression& model) {
        dag_syntax_store fresh;
        dag_column_store fresh_columns;
        richter_dag_manifest::expression_lister_t lister(fresh, fresh);
        richter_dag_manifest::call_indexer_t call_indexer(fresh, fresh, fresh, lister);
        richter_dag_manifest::column_indexer_t column_indexer(fresh_columns, manifest.column_hasher_, fresh_columns);
        richter_dag_manifest::model_indexer_t indexer(fresh, lister, call_indexer, fresh_columns,
                                                      manifest.evaluation_lister_, manifest.evaluation_picker_,
                                                      column_indexer);
        indexer.index_model(model);
        const dag_syntax_store& kept = manifest.syntax_store_;
        const std::vector<expression*> reached = find_reached(model);
        size_t node_count = 0;
        for (expression* const e : reached) {
            node_count += e->nodes.size();
            if (e != &model) {
                EXPECT_GT(kept.get_callers(e), 0u);
            }
            EXPECT_EQ(kept.get_callers(e), fresh.get_callers(e));
            for (const auto& [id, held] : e->nodes) {
                ASSERT_EQ(kept.get_usages(id), fresh.get_usages(id)) << "node " << id;
                ASSERT_FALSE(kept.get_usages(id).empty()) << "node " << id;
            }
            ASSERT_FALSE(has_cycle(*e)) << "a cycle";
            std::unordered_set<node_id> walked;
            std::vector<node_id> pending(e->roots.begin(), e->roots.end());
            while (!pending.empty()) {
                const node_id id = pending.back();
                pending.pop_back();
                if (!walked.insert(id).second) continue;
                const node::call* const call = std::get_if<node::call>(&e->nodes.at(id).content);
                if (call != nullptr) pending.insert(pending.end(), call->children.begin(), call->children.end());
            }
            EXPECT_EQ(walked.size(), e->nodes.size());
        }
        ASSERT_EQ(kept.get_node_count(), node_count);
        ASSERT_EQ(kept.get_call_count(), fresh.get_call_count());
        std::set<std::pair<expression*, node_id>> kept_calls;
        std::set<std::pair<expression*, node_id>> fresh_calls;
        for (size_t index = 0; index < kept.get_call_count(); ++index) {
            kept_calls.insert(kept.get_call(index));
            fresh_calls.insert(fresh.get_call(index));
        }
        EXPECT_EQ(kept_calls, fresh_calls);
        const auto& kept_helpers = kept.get_helpers();
        const auto& fresh_helpers = fresh.get_helpers();
        EXPECT_EQ(std::set<std::shared_ptr<const function_definition>>(kept_helpers.begin(), kept_helpers.end()),
                  std::set<std::shared_ptr<const function_definition>>(fresh_helpers.begin(), fresh_helpers.end()));
        EXPECT_EQ(kept_helpers.size(), reached.size() - 1);
        EXPECT_EQ(manifest.column_store_.get_keyed(), &model);
        ASSERT_EQ(manifest.column_store_.get_column_count(), model.nodes.size());
        std::vector<evaluation*> evaluations;
        for (const auto& [found, root] : manifest.evaluation_lister_.list_evaluations(&model))
            evaluations.push_back(found);
        for (const auto& [id, held] : model.nodes) {
            const size_t hash = manifest.column_hasher_.hash_columns(id, evaluations);
            EXPECT_TRUE(manifest.column_store_.get_nodes(hash).contains(id)) << "node " << id;
            EXPECT_TRUE(fresh_columns.get_nodes(hash).contains(id)) << "node " << id;
        }
    }

    // A kept evaluation against a fresh one, record for record, down through every evaluation each owns. Recursive.
    static void expect_evaluation_is_fresh(const evaluation& kept, const evaluation& fresh) {
        EXPECT_EQ(kept.expression, fresh.expression);
        EXPECT_EQ(kept.owners, fresh.owners);
        ASSERT_EQ(kept.records.size(), fresh.records.size());
        for (const auto& [id, fresh_record] : fresh.records) {
            ASSERT_TRUE(kept.records.contains(id)) << "node " << id;
            const record& kept_record = kept.records.at(id);
            ASSERT_EQ(kept_record.outputs, fresh_record.outputs) << "node " << id;
            ASSERT_EQ(kept_record.steps, fresh_record.steps) << "node " << id;
            ASSERT_EQ(kept_record.evaluations.size(), fresh_record.evaluations.size()) << "node " << id;
            for (size_t index = 0; index < fresh_record.evaluations.size(); ++index) {
                EXPECT_EQ(kept_record.evaluations[index]->arguments, fresh_record.evaluations[index]->arguments)
                    << "node " << id;
                expect_evaluation_is_fresh(*kept_record.evaluations[index], *fresh_record.evaluations[index]);
            }
        }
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
            EXPECT_LE(kept.get_steps(kept_root), kept.get_budget());
            ASSERT_EQ(kept_root.evaluations.size(), 1u);
            expect_evaluation_is_fresh(*kept_root.evaluations.front(), *fresh_root.evaluations.front());
        }
    }

    // Starts a model on the manifest, traced and listed.
    static std::shared_ptr<const function_definition> start(richter_benioff_manifest& manifest,
                                                            const std::vector<sample>& samples) {
        richter_dag_manifest& dag = manifest.dag_;
        const std::shared_ptr<const function_definition> model =
            dag.model_synthesizer_.synthesize_model(samples, k_core_default_budget);
        EXPECT_NE(model, nullptr);
        if (model == nullptr) return model;
        EXPECT_TRUE(dag.model_tracer_.trace_model(*model, samples, k_core_default_budget));
        dag.model_indexer_.index_model(*model->expression);
        return model;
    }
};

}

TEST_F(RichterBenioffManifestIntegrationTest, KeepsEverythingFreshThroughEveryMoveAndGoingBackOnAThreeBitAdder) {
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_benioff_manifest manifest(make_settings(7, 5), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    richter_dag_manifest& dag = manifest.dag_;
    for (size_t round = 0; round < 80; ++round) {
        manifest.backtracking_runner_.run_moves(*model, 4);
        expect_store_is_fresh(dag, *model->expression);
        expect_trace_is_fresh(dag, *model, samples);
        EXPECT_EQ(dag.size_counter_.count_size(*model->expression), dag.syntax_store_.get_node_count());
        if (::testing::Test::HasFailure()) {
            ADD_FAILURE() << "after round " << round << "\n" << dag.model_printer_.print_model(*model);
            return;
        }
    }
    EXPECT_GT(manifest.checkpoint_store_.get_checkpoint_count(), 0u);
    EXPECT_LE(manifest.checkpoint_store_.get_checkpoint_count(), 3u);
}

// Creating helpers among other moves, at one place after another: each one made is called twice at least when it is
// made, and everything kept stays fresh.
TEST_F(RichterBenioffManifestIntegrationTest, CreatingAHelperBySamplingGivesItTwoCallersAndKeepsEverythingFresh) {
    const std::vector<sample> samples = make_arithmetic(4, 128, false);
    richter_benioff_manifest manifest(make_settings(3, 1000), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    richter_dag_manifest& dag = manifest.dag_;
    size_t created = 0;
    for (size_t attempt = 0; attempt < 1500; ++attempt) {
        if (attempt % 10 == 0) manifest.backtracking_runner_.run_moves(*model, 1);
        const size_t node_count = dag.syntax_store_.get_node_count();
        const std::pair<expression*, node_id> place = dag.syntax_store_.get_node((attempt * 7919) % node_count);
        manifest.place_store_.set_place(place.first, place.second);
        const size_t helpers_before = dag.syntax_store_.get_helpers().size();
        if (!manifest.helper_creator_.try_create_helper(*model->expression)) continue;
        ++created;
        ASSERT_EQ(dag.syntax_store_.get_helpers().size(), helpers_before + 1);
        EXPECT_GE(dag.syntax_store_.get_callers(dag.syntax_store_.get_helpers().back()->expression.get()), 2u);
        expect_store_is_fresh(dag, *model->expression);
        expect_trace_is_fresh(dag, *model, samples);
        if (::testing::Test::HasFailure()) {
            ADD_FAILURE() << "after attempt " << attempt << "\n" << dag.model_printer_.print_model(*model);
            return;
        }
    }
    EXPECT_GT(created, 0u);
}

// A model over x0, x1, x2 that gives xor(x0, x1) by calling `g` and xor(x1, x2) by its own syntax, and `g(a, b)`,
// built by hand so that the two cuts shared are known: one in the model, one in `g`, each of two inputs.
struct RichterBenioffSharedHelperIntegrationTest : public RichterBenioffManifestIntegrationTest {
    std::vector<sample> samples = make_samples();
    richter_benioff_manifest manifest{make_settings(1, 1000), samples};
    richter_dag_manifest& dag = manifest.dag_;
    std::shared_ptr<expression> g_expression = make_expression(2);
    std::shared_ptr<expression> model_expression = make_expression(3);
    std::shared_ptr<const function_definition> g;
    std::shared_ptr<const function_definition> model;
    cut g_cut;
    cut model_cut;

    static std::vector<sample> make_samples() {
        std::vector<sample> made;
        for (uint64_t bits = 0; bits < 8; ++bits) {
            const std::vector<bool> row = make_inputs(bits, 3);
            made.push_back(sample{.inputs = row, .outputs = {row[0] != row[1], row[1] != row[2]}});
        }
        return made;
    }
    static std::shared_ptr<expression> make_expression(size_t parameter_count) {
        return std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
    }
    node_id param(expression& e, size_t index) {
        const node_id id = dag.id_maker_.make_id();
        e.nodes.emplace(id, node{.content = node::param{.index = index}});
        return id;
    }
    node_id call(expression& e, const std::shared_ptr<const function_definition>& definition,
                 std::vector<node_id> children) {
        const node_id id = dag.id_maker_.make_id();
        e.nodes.emplace(id, node{.content = node::call{.definition = definition, .children = std::move(children)}});
        return id;
    }
    // Finishes the model, whose second root `second_root` roots the model's cut over the param nodes `frontier`.
    void finish(node_id g_root, std::vector<node_id> g_frontier, node_id second_root, std::vector<node_id> frontier,
                node_id first_root) {
        g_cut = cut{.expression = g_expression.get(), .root = g_root, .frontier = std::move(g_frontier)};
        model_cut = cut{.expression = model_expression.get(), .root = second_root, .frontier = std::move(frontier)};
        model_expression->roots = {first_root, second_root};
        model = dag.definition_maker_.make_definition("model", model_expression);
        ASSERT_TRUE(dag.model_tracer_.trace_model(*model, samples, k_core_default_budget));
        dag.model_indexer_.index_model(*model_expression);
    }
    std::vector<dag_usage> usages(node_id id) {
        const std::set<dag_usage>& kept = dag.syntax_store_.get_usages(id);
        return std::vector<dag_usage>(kept.begin(), kept.end());
    }
    bool share(const cut& body, const cut& caller) {
        return manifest.helper_sharer_.try_share_helper(dag.cut_reader_.read_cut(body), usages(body.root),
                                                        dag.cut_reader_.read_cut(caller), usages(caller.root));
    }
};

// `g(a, b)` is and(or(a, b), not(and(a, b))) and the model spells xor(x1, x2) the same way.
TEST_F(RichterBenioffSharedHelperIntegrationTest, ACutOfTheModelAndACutOfAHelperShareOneHelper) {
    expression& in_g = *g_expression;
    const node_id a = param(in_g, 0);
    const node_id b = param(in_g, 1);
    const node_id g_root = call(in_g, dag.and_definition_,
                                {call(in_g, dag.or_definition_, {a, b}),
                                 call(in_g, dag.not_definition_, {call(in_g, dag.and_definition_, {a, b})})});
    in_g.roots = {g_root};
    g = dag.definition_maker_.make_definition("g", g_expression);
    expression& e = *model_expression;
    const node_id x1 = param(e, 1);
    const node_id x2 = param(e, 2);
    const node_id first_root = call(e, g, {param(e, 0), x1});
    const node_id second_root = call(e, dag.and_definition_,
                                     {call(e, dag.or_definition_, {x1, x2}),
                                      call(e, dag.not_definition_, {call(e, dag.and_definition_, {x1, x2})})});
    finish(g_root, {a, b}, second_root, {x1, x2}, first_root);
    ASSERT_TRUE(share(model_cut, g_cut));
    ASSERT_EQ(dag.syntax_store_.get_helpers().size(), 2u);
    const std::shared_ptr<const function_definition> shared = dag.syntax_store_.get_helpers().back();
    EXPECT_EQ(dag.syntax_store_.get_callers(shared->expression.get()), 2u);
    EXPECT_EQ(std::get<node::call>(in_g.nodes.at(in_g.roots.front()).content).definition, shared);
    EXPECT_EQ(std::get<node::call>(e.nodes.at(e.roots.back()).content).definition, shared);
    EXPECT_EQ(in_g.nodes.size(), 3u);
    expect_store_is_fresh(dag, e);
    expect_trace_is_fresh(dag, *model, samples);
}

// `g(a, b)` is not(not(xor(a, b))) and the model gives xor(x1, x2) as not(not(g(x1, x2))): the model's cut holds a
// call of `g`, so a helper made of it, called from `g`, would have `g` reach itself.
TEST_F(RichterBenioffSharedHelperIntegrationTest, AHelperThatWouldReachTheExpressionCallingItIsRefusedAndTheOtherWayIsShared) {
    expression& in_g = *g_expression;
    const node_id a = param(in_g, 0);
    const node_id b = param(in_g, 1);
    const node_id g_root = call(
        in_g, dag.not_definition_, {call(in_g, dag.not_definition_, {call(in_g, dag.xor_definition_, {a, b})})});
    in_g.roots = {g_root};
    g = dag.definition_maker_.make_definition("g", g_expression);
    expression& e = *model_expression;
    const node_id x1 = param(e, 1);
    const node_id x2 = param(e, 2);
    const node_id first_root = call(e, g, {param(e, 0), x1});
    const node_id second_root =
        call(e, dag.not_definition_, {call(e, dag.not_definition_, {call(e, g, {x1, x2})})});
    finish(g_root, {a, b}, second_root, {x1, x2}, first_root);
    const expression g_before = in_g;
    const expression model_before = e;
    EXPECT_FALSE(share(model_cut, g_cut));
    EXPECT_EQ(in_g, g_before);
    EXPECT_EQ(e, model_before);
    EXPECT_EQ(dag.syntax_store_.get_helpers().size(), 1u);
    expect_store_is_fresh(dag, e);
    expect_trace_is_fresh(dag, *model, samples);
    ASSERT_TRUE(share(g_cut, model_cut));
    ASSERT_EQ(dag.syntax_store_.get_helpers().size(), 2u);
    const std::shared_ptr<const function_definition> shared = dag.syntax_store_.get_helpers().back();
    EXPECT_EQ(dag.syntax_store_.get_callers(shared->expression.get()), 2u);
    EXPECT_EQ(std::get<node::call>(e.nodes.at(e.roots.back()).content).definition, shared);
    expect_store_is_fresh(dag, e);
    expect_trace_is_fresh(dag, *model, samples);
}

TEST_F(RichterBenioffManifestIntegrationTest, ACheckpointRestoredIsTheModelItWasKeptAsAndStaysSoWhateverComesNext) {
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_benioff_manifest manifest(make_settings(11, 5), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    richter_dag_manifest& dag = manifest.dag_;
    manifest.backtracking_runner_.run_moves(*model, 30);
    ASSERT_GT(manifest.checkpoint_store_.get_checkpoint_count(), 0u);
    const checkpoint kept = manifest.checkpoint_store_.get_checkpoint(0);
    const std::string printed = dag.model_printer_.print_model(*kept.model);
    manifest.checkpoint_restorer_.restore_checkpoint(*model, *kept.model);
    EXPECT_EQ(dag.model_printer_.print_model(*model), printed);
    EXPECT_EQ(dag.syntax_store_.get_node_count(), kept.size);
    expect_store_is_fresh(dag, *model->expression);
    expect_trace_is_fresh(dag, *model, samples);
    for (size_t move = 0; move < 30; ++move) {
        manifest.vocabulary_refresher_.refresh_vocabulary();
        manifest.model_perturber_.perturb_model(*model->expression);
    }
    EXPECT_EQ(dag.model_printer_.print_model(*kept.model), printed);
    expect_store_is_fresh(dag, *model->expression);
    expect_trace_is_fresh(dag, *model, samples);
}

TEST_F(RichterBenioffManifestIntegrationTest, TwoSearchesOfTheSameSettingsSearchAlike) {
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_benioff_manifest first(make_settings(5, 5), samples);
    richter_benioff_manifest second(make_settings(5, 5), samples);
    const std::shared_ptr<const function_definition> first_model = start(first, samples);
    const std::shared_ptr<const function_definition> second_model = start(second, samples);
    ASSERT_NE(first_model, nullptr);
    ASSERT_NE(second_model, nullptr);
    for (size_t round = 0; round < 40; ++round) {
        first.backtracking_runner_.run_moves(*first_model, 4);
        second.backtracking_runner_.run_moves(*second_model, 4);
        ASSERT_EQ(first.dag_.model_printer_.print_model(*first_model),
                  second.dag_.model_printer_.print_model(*second_model)) << "round " << round;
    }
}

TEST_F(RichterBenioffManifestIntegrationTest, TheBestModelKeptIsTheSmallestSeenAndFitsTheData) {
    const std::vector<sample> samples = make_arithmetic(4, 120, false);
    richter_benioff_manifest manifest(make_settings(3, 5), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    richter_dag_manifest& dag = manifest.dag_;
    const size_t start_size = dag.size_counter_.count_size(*model->expression);
    manifest.backtracking_runner_.run_moves(*model, 400);
    const std::shared_ptr<const function_definition>& best = manifest.best_model_.get_model();
    ASSERT_NE(best, nullptr);
    EXPECT_LE(dag.best_model_store_.get_size(), start_size);
    EXPECT_EQ(dag.size_counter_.count_size(*best->expression), dag.best_model_store_.get_size());
    const accuracy measured = dag.accuracy_measurer_.measure_accuracy(*best, samples);
    EXPECT_EQ(measured.rows, 1.0);
}

TEST_F(RichterBenioffManifestIntegrationTest, EveryCheckpointKeptFitsTheData) {
    const std::vector<sample> samples = make_arithmetic(4, 120, false);
    richter_benioff_manifest manifest(make_settings(3, 5), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    manifest.backtracking_runner_.run_moves(*model, 300);
    ASSERT_GT(manifest.checkpoint_store_.get_checkpoint_count(), 0u);
    for (size_t index = 0; index < manifest.checkpoint_store_.get_checkpoint_count(); ++index) {
        const checkpoint& kept = manifest.checkpoint_store_.get_checkpoint(index);
        EXPECT_EQ(manifest.dag_.accuracy_measurer_.measure_accuracy(*kept.model, samples).rows, 1.0);
    }
}
