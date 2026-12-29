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
#include "value_objects/richter_aki_manifest.hpp"

namespace {

// Aki's search on adders, episode by episode, every kind of move chosen by the tree search: after every episode,
// everything the writes keep is rebuilt from scratch and compared, as for Oldham; two searches of the same settings
// search alike, though every episode starts again from the start model; and the best model kept is the smallest seen.
struct RichterAkiManifestIntegrationTest : public ::testing::Test {
    static richter_mallet_settings make_mallet_settings(uint64_t seed) {
        return richter_mallet_settings{.gutenberg = richter_gutenberg_settings{.dag = {.richter = {.seed = seed,
                                                          .law_permille = 0,
                                                          .growing_law_permille = 200,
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
                                                          .cut_max_depth = 6,
                                                          .budget = k_core_default_budget},
                                              .merge_permille = 0},
                                      .wire_temperature = 2.0,
                                      .max_drawn_wires = k_core_default_max_drawn_wires,
                                      .added_wires = k_core_default_added_wires},
                                         .deliberate_cuts = 8};
    }

    static richter_aki_settings make_settings(uint64_t seed, size_t first_moves) {
        richter_mallet_settings mallet = make_mallet_settings(seed);
        mallet.gutenberg.dag.richter.law_permille = 150;
        mallet.gutenberg.dag.richter.helper_permille = 100;
        mallet.gutenberg.dag.merge_permille = 100;
        return richter_aki_settings{.oldham = {.mallet = mallet,
                                               .max_wire_set_size = k_core_default_max_wire_set_size,
                                               .wire_pool_size = k_core_default_wire_pool_size,
                                               .max_wire_set_tries = k_core_default_max_wire_set_tries},
                                    .monte_carlo = richter_monte_carlo_settings{.seed = seed + 1,
                                                                                .exploration_constant = 1.0,
                                                                                .best_weight = 0.5,
                                                                                .widening_constant = 1.0,
                                                                                .widening_exponent = 0.5,
                                                                                .commit_visits = 8},
                                    .move_increment = first_moves,
                                    .episodes_per_increment = 8};
    }

    // Registers the minimum, random and extending proposers, as the runtime does.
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

    // Starts a model on the manifest, saved as the root with the node ID made next.
    static std::shared_ptr<const function_definition> start(richter_aki_manifest& manifest,
                                                            const std::vector<sample>& samples) {
        richter_dag_manifest& dag = manifest.oldham_.mallet_.kanamori_.gutenberg_.dag_;
        const std::shared_ptr<const function_definition> model =
            dag.model_synthesizer_.synthesize_model(samples, k_core_default_budget);
        EXPECT_NE(model, nullptr);
        if (model == nullptr) return model;
        EXPECT_TRUE(dag.model_tracer_.trace_model(*model, samples, k_core_default_budget));
        manifest.root_model_store_.set_root(*model->expression);
        manifest.root_model_store_.set_root_next_id(dag.id_store_.get_next_id());
        return model;
    }
};

}

TEST_F(RichterAkiManifestIntegrationTest, KeepsEverythingFreshThroughEveryEpisodeOnAThreeBitAdder) {
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_aki_manifest manifest(make_settings(7, 4), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    richter_dag_manifest& dag = manifest.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    for (size_t episode = 0; episode < 40; ++episode) {
        manifest.episode_runner_.run_episode(*model);
        expect_store_is_fresh(dag, *model->expression);
        expect_trace_is_fresh(dag, *model, samples);
        EXPECT_EQ(dag.size_counter_.count_size(*model->expression), dag.syntax_store_.get_node_count());
        if (::testing::Test::HasFailure()) {
            ADD_FAILURE() << "after episode " << episode << "\n" << dag.model_printer_.print_model(*model);
            return;
        }
    }
}

TEST_F(RichterAkiManifestIntegrationTest, EveryEpisodeStartsAgainFromTheStartModel) {
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_aki_manifest manifest(make_settings(11, 3), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    const expression root = *model->expression;
    for (size_t episode = 0; episode < 5; ++episode)
        manifest.episode_runner_.run_episode(*model);
    richter_dag_manifest& dag = manifest.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    manifest.model_restorer_.restore_model(*model);
    EXPECT_EQ(*model->expression, root);
    expect_store_is_fresh(dag, *model->expression);
    expect_trace_is_fresh(dag, *model, samples);
}

TEST_F(RichterAkiManifestIntegrationTest, TwoSearchesOfTheSameSettingsSearchAlike) {
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_aki_manifest first(make_settings(5, 3), samples);
    richter_aki_manifest second(make_settings(5, 3), samples);
    const std::shared_ptr<const function_definition> first_model = start(first, samples);
    const std::shared_ptr<const function_definition> second_model = start(second, samples);
    ASSERT_NE(first_model, nullptr);
    ASSERT_NE(second_model, nullptr);
    richter_dag_manifest& first_dag = first.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    richter_dag_manifest& second_dag = second.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    for (size_t episode = 0; episode < 20; ++episode) {
        first.episode_runner_.run_episode(*first_model);
        second.episode_runner_.run_episode(*second_model);
        ASSERT_EQ(first_dag.size_counter_.count_size(*first_model->expression),
                  second_dag.size_counter_.count_size(*second_model->expression)) << "episode " << episode;
    }
    EXPECT_EQ(first_dag.best_model_store_.get_size(), second_dag.best_model_store_.get_size());
}

TEST_F(RichterAkiManifestIntegrationTest, TheBestModelKeptIsTheSmallestSeenAndFitsTheData) {
    const std::vector<sample> samples = make_arithmetic(4, 120, false);
    richter_aki_manifest manifest(make_settings(3, 6), samples);
    const std::shared_ptr<const function_definition> model = start(manifest, samples);
    ASSERT_NE(model, nullptr);
    richter_dag_manifest& dag = manifest.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    const size_t start_size = dag.size_counter_.count_size(*model->expression);
    for (size_t episode = 0; episode < 30; ++episode)
        manifest.episode_runner_.run_episode(*model);
    const std::shared_ptr<const function_definition>& best = manifest.best_model_.get_model();
    ASSERT_NE(best, nullptr);
    EXPECT_LE(dag.best_model_store_.get_size(), start_size);
    EXPECT_EQ(dag.size_counter_.count_size(*best->expression), dag.best_model_store_.get_size());
    const accuracy measured = dag.accuracy_measurer_.measure_accuracy(*best, samples);
    EXPECT_EQ(measured.rows, 1.0);
}

TEST_F(RichterAkiManifestIntegrationTest, NothingButTheTreeSearchsChoicesSteersTheSearch) {
    // Another seed for everything but the tree search: from the same start model, the same models are made.
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    richter_aki_settings reseeded = make_settings(5, 3);
    reseeded.oldham.mallet.gutenberg.dag.richter.seed = 99;
    richter_aki_manifest first(make_settings(5, 3), samples);
    richter_aki_manifest second(reseeded, samples);
    const std::shared_ptr<const function_definition> first_model = start(first, samples);
    const std::shared_ptr<const function_definition> second_model = start(second, samples);
    ASSERT_NE(first_model, nullptr);
    ASSERT_NE(second_model, nullptr);
    richter_dag_manifest& first_dag = first.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    richter_dag_manifest& second_dag = second.oldham_.mallet_.kanamori_.gutenberg_.dag_;
    ASSERT_EQ(first_dag.model_printer_.print_model(*first_model), second_dag.model_printer_.print_model(*second_model));
    for (size_t episode = 0; episode < 20; ++episode) {
        first.episode_runner_.run_episode(*first_model);
        second.episode_runner_.run_episode(*second_model);
        ASSERT_EQ(first_dag.model_printer_.print_model(*first_model),
                  second_dag.model_printer_.print_model(*second_model)) << "episode " << episode;
    }
}
