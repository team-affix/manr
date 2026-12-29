#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "synthesizers/boolean_helper_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/richter_dag_manifest.hpp"

namespace {

// The shared-syntax manifest's own constituents driven move by move on adders and a multiplier, and after every move
// everything the writes keep is rebuilt from scratch and compared: the lists of nodes and usages against a fresh
// index, the model against the rules that it has no cycle and that every node is reached from a root, and the trace
// against a fresh evaluation, record for record and step total for step total.
struct RichterDagManifestIntegrationTest : public ::testing::Test {
    static richter_dag_settings make_settings(uint64_t seed) {
        return make_mixed_settings(seed, 0, 0, 0);
    }

    // Settings drawing a law, a helper move and a merge as often as given, in thousandths of the iterations.
    static richter_dag_settings make_mixed_settings(uint64_t seed, size_t law_permille, size_t helper_permille,
                                                    size_t merge_permille) {
        return richter_dag_settings{.richter = {.seed = seed,
                                                .law_permille = law_permille,
                                                .growing_law_permille = 200,
                                                .helper_permille = helper_permille,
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
                                    .merge_permille = merge_permille};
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
            if (e != &model) EXPECT_GT(kept.get_callers(e), 0u);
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

    // A model over two input bits built node by node, traced on all four rows (its outputs being what it gives) and
    // listed, ready for hand-made cuts.
    struct built_model {
        std::unique_ptr<richter_dag_manifest> manifest;
        std::shared_ptr<expression> e;
        std::shared_ptr<const function_definition> definition;
        std::vector<sample> samples;
    };

    static built_model make_model() {
        built_model built{.manifest = std::make_unique<richter_dag_manifest>(make_settings(1)),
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
            const columns arguments{.row_count = 1,
                                    .bits = {bit_column::pack({inputs[0]}), bit_column::pack({inputs[1]})}};
            const std::unique_ptr<evaluation> evaluated =
                manifest.tracing_evaluator_.evaluate(built.e, arguments, remaining_steps);
            std::vector<bool> outputs;
            for (const node_id root : built.e->roots)
                outputs.push_back(manifest.bit_reader_.read_bit(evaluated->records.at(root).outputs, 0));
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
        EXPECT_EQ(static_cast<long long>(size_before) - static_cast<long long>(size_after), planned_gain);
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

    // What a search did: how many iterations changed the size, and the most helpers the model had at once.
    struct search_record {
        size_t changes;
        size_t most_helpers;
    };

    // Starts a model and runs the search's own iterations, every kind of move as the settings draw them, checking
    // everything after each.
    static search_record check_search(const std::vector<sample>& samples, const richter_dag_settings& settings,
                                      size_t iterations) {
        richter_dag_manifest manifest(settings);
        search_record searched{.changes = 0, .most_helpers = 0};
        const std::shared_ptr<const function_definition> model =
            manifest.model_synthesizer_.synthesize_model(samples, k_core_default_budget);
        EXPECT_NE(model, nullptr);
        if (model == nullptr) return searched;
        EXPECT_TRUE(manifest.model_tracer_.trace_model(*model, samples, k_core_default_budget));
        manifest.model_searcher_.search_model(*model, 0);
        expect_store_is_fresh(manifest, *model->expression);
        for (size_t iteration = 0; iteration < iterations; ++iteration) {
            const size_t size_before = manifest.syntax_store_.get_node_count();
            manifest.model_searcher_.search_model(*model, 1);
            searched.changes += manifest.syntax_store_.get_node_count() != size_before ? 1 : 0;
            searched.most_helpers = std::max(searched.most_helpers, manifest.syntax_store_.get_helpers().size());
            expect_store_is_fresh(manifest, *model->expression);
            expect_trace_is_fresh(manifest, *model, samples);
            EXPECT_EQ(manifest.size_counter_.count_size(*model->expression), manifest.syntax_store_.get_node_count());
            if (::testing::Test::HasFailure()) {
                ADD_FAILURE() << "after iteration " << iteration << "\n" << manifest.model_printer_.print_model(*model);
                return searched;
            }
        }
        return searched;
    }
};

}

TEST_F(RichterDagManifestIntegrationTest, KeepsEveryListAndTheTraceFreshOnAThreeBitAdder) {
    EXPECT_GT(check_moves(make_arithmetic(3, 64, false), make_settings(3), 400), 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEveryListAndTheTraceFreshOnAThreeBitAdderWithAnotherSeed) {
    EXPECT_GT(check_moves(make_arithmetic(3, 64, false), make_settings(5), 400), 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEveryListAndTheTraceFreshOnAFourBitMultiplier) {
    EXPECT_GT(check_moves(make_arithmetic(4, 120, true), make_settings(11), 400), 0u);
}

// Nothing is interned: the start model is written as one tree per output bit, so every node has one usage.
TEST_F(RichterDagManifestIntegrationTest, AStartModelIsATreeForEachOutputBit) {
    richter_dag_manifest manifest(make_settings(1));
    const std::vector<sample> samples = make_arithmetic(3, 64, false);
    const std::shared_ptr<const function_definition> model =
        manifest.model_synthesizer_.synthesize_model(samples, k_core_default_budget);
    ASSERT_NE(model, nullptr);
    manifest.model_indexer_.index_model(*model->expression);
    expect_store_is_fresh(manifest, *model->expression);
    for (const auto& [id, held] : model->expression->nodes)
        EXPECT_EQ(manifest.syntax_store_.get_usages(id).size(), 1u) << "node " << id;
}

// y0 = or(not(and(x0, x1)), x0) and y1 = or(not(and(x1, x0)), x0): writing and(x0, x1) in place of the second `and`
// gives the second `not` the same bits as the first, but nothing is interned or merged by the write, so both stay. The
// candidate shares the params of the cut, so the write adds one node and frees one.
TEST_F(RichterDagManifestIntegrationTest, AParentMadeEqualToAnotherNodeStaysANodeOfItsOwn) {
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
                    {dag_usage{.parent = second_not, .slot = 0}}, make_candidate(built, 2, body), 0, 8);
    EXPECT_NE(built.e->roots[0], built.e->roots[1]);
    EXPECT_FALSE(built.e->nodes.contains(second));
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

// s = xor(x0, x1) is read by y0 = and(s, x0) and y1 = or(s, x1); writing xor(x1, x0) in place of s takes both
// usages, so s goes and both outputs read the new node.
TEST_F(RichterDagManifestIntegrationTest, EveryUsageOfASharedRootTakesTheCandidate) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id shared = add_call(built, manifest.xor_definition_, {x0, x1});
    const node_id reader = add_call(built, manifest.or_definition_, {shared, x1});
    const node_id other = add_call(built, manifest.and_definition_, {shared, x0});
    built.e->roots = {other, reader};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 1}});
    body->nodes.emplace(2, node{.content = node::param{.index = 0}});
    body->nodes.emplace(3, node{.content = node::call{.definition = manifest.xor_definition_, .children = {1, 2}}});
    body->roots = {3};
    const std::set<dag_usage>& usages = manifest.syntax_store_.get_usages(shared);
    write_candidate(built, cut{.expression = built.e.get(), .root = shared, .frontier = {x0, x1}},
                    std::vector<dag_usage>(usages.begin(), usages.end()), make_candidate(built, 2, body), 0, 5);
    EXPECT_FALSE(built.e->nodes.contains(shared));
    const node_id written = std::get<node::call>(built.e->nodes.at(reader).content).children[0];
    EXPECT_EQ(std::get<node::call>(built.e->nodes.at(other).content).children[0], written);
}

// s = xor(x0, x1) is read by y0 = not(s) and y1 = and(s, x0). A cut of y0's root takes s in, but y1 still reads s,
// so writing xor(not(x0), x1) there frees y0's `not` alone: s and what it reads stay for y1.
TEST_F(RichterDagManifestIntegrationTest, ANodeOfTheCutThatAParentOutsideItUsesStays) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id shared = add_call(built, manifest.xor_definition_, {x0, x1});
    const node_id negated = add_call(built, manifest.not_definition_, {shared});
    const node_id other = add_call(built, manifest.and_definition_, {shared, x0});
    built.e->roots = {negated, other};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->nodes.emplace(2, node{.content = node::call{.definition = manifest.not_definition_, .children = {1}}});
    body->nodes.emplace(3, node{.content = node::param{.index = 1}});
    body->nodes.emplace(4, node{.content = node::call{.definition = manifest.xor_definition_, .children = {2, 3}}});
    body->roots = {4};
    write_candidate(built, cut{.expression = built.e.get(), .root = negated, .frontier = {}},
                    {dag_usage{.parent = std::nullopt, .slot = 0}}, make_candidate(built, 2, body), -1, 6);
    EXPECT_TRUE(built.e->nodes.contains(shared));
    EXPECT_EQ(std::get<node::call>(built.e->nodes.at(other).content).children[0], shared);
}

// y0 = not(x0), which never reads x1: a candidate of both arguments, and(not(x0), or(x1, not(x1))), shares x0, the
// param of the cut, and makes a new param node for each read of x1, whose record is the argument's column.
TEST_F(RichterDagManifestIntegrationTest, ACandidateBringsAParamTheModelLackedAsNewNodes) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id negated = add_call(built, manifest.not_definition_, {x0});
    built.e->roots = {negated};
    finish_model(built);

    const std::shared_ptr<expression> body = std::make_shared<expression>();
    body->nodes.emplace(3, node{.content = node::param{.index = 0}});
    body->nodes.emplace(4, node{.content = node::call{.definition = manifest.not_definition_, .children = {3}}});
    body->nodes.emplace(5, node{.content = node::param{.index = 1}});
    body->nodes.emplace(6, node{.content = node::param{.index = 1}});
    body->nodes.emplace(7, node{.content = node::call{.definition = manifest.not_definition_, .children = {6}}});
    body->nodes.emplace(8, node{.content = node::call{.definition = manifest.or_definition_, .children = {5, 7}}});
    body->nodes.emplace(9, node{.content = node::call{.definition = manifest.and_definition_, .children = {4, 8}}});
    body->roots = {9};
    write_candidate(built, cut{.expression = built.e.get(), .root = negated, .frontier = {}},
                    {dag_usage{.parent = std::nullopt, .slot = 0}}, make_candidate(built, 2, body), -5, 7);
}

// A candidate with the cut's own content is still new: the root is replaced by a node of another ID.
TEST_F(RichterDagManifestIntegrationTest, ACandidateWithTheCutsOwnContentIsANewNode) {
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
    write_candidate(built, cut{.expression = built.e.get(), .root = both, .frontier = {x0, x1}},
                    {dag_usage{.parent = std::nullopt, .slot = 0}}, make_candidate(built, 2, body), 0, 3);
    EXPECT_NE(built.e->roots.front(), both);
}

// r = and(x1, x1) is read by not(r) and by p = and(not(r), r); y0 = p and y1 = and(not(x1), x1). Every usage of r
// becomes x1, the param of the cut: r goes, and not(r), now the content of not(x1), stays a node of its own.
TEST_F(RichterDagManifestIntegrationTest, EveryUsageOfARootTakesTheCandidateAndNothingMerges) {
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
                    make_candidate(built, 2, body), 1, 5);
    EXPECT_EQ(built.e->roots, (std::vector<node_id>{first, second}));
    EXPECT_EQ(built.e->nodes.at(negated_twice), built.e->nodes.at(negated));
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEverythingFreshThroughEveryKindOfMoveOnAThreeBitAdder) {
    EXPECT_GT(check_search(make_arithmetic(3, 64, false), make_mixed_settings(2, 250, 250, 250), 600).changes, 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEverythingFreshThroughEveryKindOfMoveOnAFourBitMultiplier) {
    EXPECT_GT(check_search(make_arithmetic(4, 120, true), make_mixed_settings(7, 250, 250, 250), 400).changes, 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEverythingFreshThroughHelperMovesAlone) {
    const search_record searched =
        check_search(make_arithmetic(3, 64, false), make_mixed_settings(13, 0, 1000, 0), 300);
    EXPECT_GT(searched.most_helpers, 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEverythingFreshThroughLawsAndInliningAlone) {
    EXPECT_GT(check_search(make_arithmetic(3, 64, false), make_mixed_settings(17, 1000, 0, 0), 300).changes, 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEverythingFreshThroughMergesBetweenSynthesisMoves) {
    EXPECT_GT(check_search(make_arithmetic(3, 64, false), make_mixed_settings(19, 0, 0, 500), 400).changes, 0u);
}

TEST_F(RichterDagManifestIntegrationTest, KeepsEverythingFreshOverManySeedsOfMixedMoves) {
    for (uint64_t seed = 100; seed < 106; ++seed) {
        check_search(make_arithmetic(2, 16, seed % 2 == 0), make_mixed_settings(seed, 200, 300, 200), 250);
        if (HasFailure()) {
            ADD_FAILURE() << "seed " << seed;
            return;
        }
    }
}

// y0 = and(x0, x1) and y1 = not(or(not(x0), not(x1))), which gives the same bits: the `and` is the y1 root's one
// partner, and merging every usage of that root into it frees the root and the four nodes only it reached.
TEST_F(RichterDagManifestIntegrationTest, ANodeMergesIntoItsPartnerWithEqualBitsAndFreesWhatOnlyItReached) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x1});
    const node_id not_x0 = add_call(built, manifest.not_definition_, {x0});
    const node_id not_x1 = add_call(built, manifest.not_definition_, {x1});
    const node_id either = add_call(built, manifest.or_definition_, {not_x0, not_x1});
    const node_id negated = add_call(built, manifest.not_definition_, {either});
    built.e->roots = {both, negated};
    finish_model(built);
    ASSERT_EQ(built.e->nodes.size(), 7u);

    const std::vector<std::pair<evaluation*, record*>> listed =
        manifest.evaluation_lister_.list_evaluations(built.e.get());
    std::vector<evaluation*> evaluations;
    for (const auto& [found, root] : listed)
        evaluations.push_back(found);
    EXPECT_EQ(manifest.merge_partner_finder_.find_partners(*built.e, negated, evaluations),
              (std::vector<node_id>{both}));
    const std::set<dag_usage>& usages = manifest.syntax_store_.get_usages(negated);
    manifest.node_merger_.merge_nodes(*built.e, std::vector<dag_usage>(usages.begin(), usages.end()), both, listed);
    EXPECT_EQ(built.e->nodes.size(), 3u);
    EXPECT_EQ(built.e->roots, (std::vector<node_id>{both, both}));
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);
}

// y0 = or(and(x0, x1), x0): extracting the cut of the `and` makes a helper h(x0, x1) = and(x0, x1) called on the
// params, which stay, and inlining that call gives the model back as it was, the helper gone.
TEST_F(RichterDagManifestIntegrationTest, ExtractingACutAndInliningItsCallAreMirrorImages) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x1});
    built.e->roots = {add_call(built, manifest.or_definition_, {both, x0})};
    finish_model(built);
    const size_t steps_before = manifest.trace_.get_steps(manifest.trace_.get_records().front());

    const std::shared_ptr<const function_definition> helper = manifest.cut_extractor_.try_extract_cut(
        cut{.expression = built.e.get(), .root = both, .frontier = {}}, "h");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(built.e->nodes.size(), 4u);
    EXPECT_EQ(helper->expression->nodes.size(), 3u);
    EXPECT_EQ(manifest.syntax_store_.get_helpers(), (std::vector<std::shared_ptr<const function_definition>>{helper}));
    EXPECT_EQ(manifest.syntax_store_.get_node_count(), 7u);
    EXPECT_EQ(manifest.trace_.get_steps(manifest.trace_.get_records().front()), steps_before + k_call_steps);
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);

    ASSERT_EQ(manifest.syntax_store_.get_call_count(), 1u);
    const auto [caller, call_node] = manifest.syntax_store_.get_call(0);
    ASSERT_TRUE(manifest.call_inliner_.try_inline_call(*caller, call_node));
    EXPECT_EQ(built.e->nodes.size(), 4u);
    EXPECT_TRUE(manifest.syntax_store_.get_helpers().empty());
    EXPECT_EQ(manifest.syntax_store_.get_call_count(), 0u);
    EXPECT_EQ(manifest.trace_.get_steps(manifest.trace_.get_records().front()), steps_before);
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);
}

// y0 = xor(and(x0, x1), not(x1)): the cut of the `xor` with the `and` its one edge reads the arguments through
// not(x1); x1 is a leaf the `and` uses too, so it stays and the helper has its own copy.
TEST_F(RichterDagManifestIntegrationTest, AnExtractedCutCopiesALeafUsedOutsideItAndTakesTheArguments) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x1});
    const node_id negated = add_call(built, manifest.not_definition_, {x1});
    built.e->roots = {add_call(built, manifest.xor_definition_, {both, negated})};
    finish_model(built);

    const std::shared_ptr<const function_definition> helper = manifest.cut_extractor_.try_extract_cut(
        cut{.expression = built.e.get(), .root = built.e->roots.front(), .frontier = {both}}, "h");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->expression->parameter_count, 3u);
    EXPECT_TRUE(built.e->nodes.contains(x1));
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);
}

// y0 = and(x0, x1) and y1 = not(and(x0, x1)), one `and`: a cut of y1's root alone, the `and` its edge, may go, but a
// cut taking the `and` inside, which y0 reads too, may not.
TEST_F(RichterDagManifestIntegrationTest, ACutWhoseInteriorIsUsedOutsideItIsNotExtracted) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x1});
    const node_id negated = add_call(built, manifest.not_definition_, {both});
    built.e->roots = {both, negated};
    finish_model(built);

    EXPECT_EQ(manifest.cut_extractor_.try_extract_cut(cut{.expression = built.e.get(), .root = negated, .frontier = {}},
                                                      "h"),
              nullptr);
    EXPECT_EQ(built.e->nodes.size(), 4u);
    expect_store_is_fresh(manifest, *built.e);
    EXPECT_NE(manifest.cut_extractor_.try_extract_cut(
                  cut{.expression = built.e.get(), .root = negated, .frontier = {both}}, "h"),
              nullptr);
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);
}

// y0 = or(not(not(x0)), x1): double negation applies where it matches, and the root then reads x0.
TEST_F(RichterDagManifestIntegrationTest, ALawIsAppliedWhereItMatchesAndTakesEveryUsage) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id once = add_call(built, manifest.not_definition_, {x0});
    const node_id twice = add_call(built, manifest.not_definition_, {once});
    const node_id root = add_call(built, manifest.or_definition_, {twice, x1});
    built.e->roots = {root};
    finish_model(built);

    const term x{.content = term::param{.index = 0}};
    const term negated{.content = term::call{.definition = manifest.not_definition_, .children = {x}}};
    const law doubled{.pattern = term{.content = term::call{.definition = manifest.not_definition_,
                                                             .children = {negated}}},
                      .rewrite = x};
    ASSERT_TRUE(manifest.law_applier_.try_apply_law(*built.e, doubled));
    EXPECT_EQ(built.e->nodes.size(), 3u);
    EXPECT_EQ(std::get<node::call>(built.e->nodes.at(built.e->roots.front()).content).children,
              (std::vector<node_id>{x0, x1}));
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);
}

// y0 = and(x0, x1): x -> not(not(x)), a law whose pattern is a variable alone, matches any node; at the `and` it
// reads the node over its children, so the root grows by two nodes.
TEST_F(RichterDagManifestIntegrationTest, ALawWhosePatternIsAVariableAloneWrapsTheNodeItMatches) {
    built_model built = make_model();
    richter_dag_manifest& manifest = *built.manifest;
    const node_id x0 = add_param(built, 0);
    const node_id x1 = add_param(built, 1);
    const node_id both = add_call(built, manifest.and_definition_, {x0, x1});
    built.e->roots = {both};
    finish_model(built);

    const term x{.content = term::param{.index = 0}};
    const term negated{.content = term::call{.definition = manifest.not_definition_, .children = {x}}};
    const law doubling{.pattern = x,
                       .rewrite = term{.content = term::call{.definition = manifest.not_definition_,
                                                             .children = {negated}}}};
    const std::optional<law_match> matched = manifest.law_matcher_.match_law(*built.e, both, doubling);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, (std::vector<node_id>{x0, x1}));
    ASSERT_TRUE(manifest.law_applier_.try_apply_law(*built.e, doubling));
    EXPECT_EQ(built.e->nodes.size(), 5u);
    expect_store_is_fresh(manifest, *built.e);
    expect_trace_is_fresh(manifest, *built.definition, built.samples);
}

namespace {

// Argument unwinding in shared syntax: a helper's context holds the rows of every call node of it, each call node's
// rows as one evaluation, and a write that frees a call node takes its evaluation out, with everything evaluated under
// it, so the helper's cuts see only the rows of the call nodes left. A call node shared by several parents is one
// evaluation, and an equal call node of its own is another. The model, over (x0, x1, x2), is
//     s = h(x0, x1),  u = h(x2, x0),  t = h(x0, x1),  y0 = or(s, u),  y1 = not(s),  y2 = xor(t, x2)
// with h(a, b) = and(a, g(b)) and g(c) = not(c): s is shared by y0 and y1, and t is a call node equal to s but its own.
// Every param node is its own. Ten rows whose bits differ from row to row (two repeat others), so a column landing on
// the wrong node, row or call shows. The model has 12 nodes, h 4 and g 2: 18 in all.
struct RichterDagArgumentUnwindingIntegrationTest : public RichterDagManifestIntegrationTest {
    richter_dag_manifest manifest{make_settings(1)};
    std::vector<std::vector<bool>> inputs{{false, false, false}, {true, false, false}, {false, true, false},
                                          {true, true, false},   {false, false, true},  {true, false, true},
                                          {false, true, true},   {true, true, true},    {true, false, false},
                                          {false, true, true}};
    std::vector<sample> samples;
    std::shared_ptr<expression> g_expression = make_expression(1);
    node_id g_c;
    node_id g_root;
    std::shared_ptr<const function_definition> g;
    std::shared_ptr<expression> h_expression = make_expression(2);
    node_id h_a;
    node_id h_b;
    node_id h_g_call;
    node_id h_root;
    std::shared_ptr<const function_definition> h;
    std::shared_ptr<expression> model_expression = make_expression(3);
    node_id s_x0;
    node_id s_x1;
    node_id s;
    node_id u_x2;
    node_id u_x0;
    node_id u;
    node_id y0;
    node_id y1;
    node_id t;
    node_id y2;
    std::shared_ptr<const function_definition> model;

    void SetUp() override {
        g_c = param(*g_expression, 0);
        g_root = call(*g_expression, manifest.not_definition_, {g_c});
        g_expression->roots = {g_root};
        g = manifest.definition_maker_.make_definition("g", g_expression);
        h_a = param(*h_expression, 0);
        h_b = param(*h_expression, 1);
        h_g_call = call(*h_expression, g, {h_b});
        h_root = call(*h_expression, manifest.and_definition_, {h_a, h_g_call});
        h_expression->roots = {h_root};
        h = manifest.definition_maker_.make_definition("h", h_expression);
        expression& e = *model_expression;
        s_x0 = param(e, 0);
        s_x1 = param(e, 1);
        s = call(e, h, {s_x0, s_x1});
        u_x2 = param(e, 2);
        u_x0 = param(e, 0);
        u = call(e, h, {u_x2, u_x0});
        y0 = call(e, manifest.or_definition_, {s, u});
        y1 = call(e, manifest.not_definition_, {s});
        t = call(e, h, {param(e, 0), param(e, 1)});
        y2 = call(e, manifest.xor_definition_, {t, param(e, 2)});
        e.roots = {y0, y1, y2};
        model = manifest.definition_maker_.make_definition("model", model_expression);
        for (const std::vector<bool>& row : inputs) {
            const bool first = row[0] && !row[1];
            const bool second = row[2] && !row[0];
            samples.push_back(sample{.inputs = row, .outputs = {first || second, !first, first != row[2]}});
        }
        ASSERT_TRUE(manifest.model_tracer_.trace_model(*model, samples, k_core_default_budget));
        manifest.model_indexer_.index_model(e);
        manifest.vocabulary_store_.set_definitions(manifest.primitives_);
    }

    static std::shared_ptr<expression> make_expression(size_t parameter_count) {
        return std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
    }
    node_id param(expression& e, size_t index) {
        const node_id id = manifest.id_maker_.make_id();
        e.nodes.emplace(id, node{.content = node::param{.index = index}});
        return id;
    }
    node_id call(expression& e, const std::shared_ptr<const function_definition>& definition,
                 std::vector<node_id> children) {
        const node_id id = manifest.id_maker_.make_id();
        e.nodes.emplace(id, node{.content = node::call{.definition = definition, .children = std::move(children)}});
        return id;
    }
    // A body over `parameter_count` params: node 1 is p(first), node 2 is p(second), and the root is `root_of` over
    // them, its first child negated when `negated` holds.
    std::shared_ptr<const function_definition> make_body(size_t parameter_count,
                                                         const std::shared_ptr<const function_definition>& root_of,
                                                         size_t first, size_t second, bool negated) {
        const std::shared_ptr<expression> body = make_expression(parameter_count);
        body->nodes.emplace(1, node{.content = node::param{.index = first}});
        body->nodes.emplace(2, node{.content = node::param{.index = second}});
        body->nodes.emplace(3, node{.content = node::call{.definition = manifest.not_definition_,
                                                          .children = {negated ? node_id{1} : node_id{2}}}});
        body->nodes.emplace(4, node{.content = node::call{.definition = root_of,
                                                          .children = negated ? std::vector<node_id>{3, 2}
                                                                              : std::vector<node_id>{1, 3}}});
        body->roots = {4};
        return manifest.definition_maker_.make_definition("candidate", body);
    }
    // Input `index` of every row, as a column.
    bit_column input_column(size_t index) const {
        std::vector<bool> made;
        for (const std::vector<bool>& row : inputs) made.push_back(row[index]);
        return bit_column::pack(made);
    }
    size_t count_evaluations(const expression* e) const {
        return manifest.evaluation_lister_.list_evaluations(e).size();
    }
    // The input columns each cut row sees, in order.
    std::multiset<std::vector<bit_column>> read_seen_inputs(const cut& read) const {
        std::multiset<std::vector<bit_column>> seen;
        for (const cut_row& row : manifest.cut_reader_.read_cut(read).rows) seen.insert(row.seen.inputs.bits);
        return seen;
    }
    size_t count_size() {
        return manifest.size_counter_.count_size(*model_expression);
    }
    // Writes a candidate in place of every usage of a cut's root, and checks the plan's gain, which counts helpers too,
    // against the size after.
    void write(const cut& written, const std::shared_ptr<const function_definition>& candidate, size_t size_after) {
        const traced_cut traced = manifest.cut_reader_.read_cut(written);
        const std::set<dag_usage>& taken = manifest.syntax_store_.get_usages(written.root);
        const std::vector<dag_usage> usages(taken.begin(), taken.end());
        const std::optional<dag_write_plan> planned = manifest.write_planner_.plan_write(traced, usages, *candidate);
        ASSERT_TRUE(planned.has_value());
        const size_t size_before = count_size();
        ASSERT_TRUE(manifest.candidate_writer_.try_write_candidate(traced, usages, candidate));
        const size_t measured = count_size();
        EXPECT_EQ(measured, size_after);
        const dag_write_plan& plan = planned.value();
        EXPECT_EQ(static_cast<long long>(plan.freed.size() + plan.helper_nodes_freed) -
                      static_cast<long long>(plan.added + plan.helper_nodes_added),
                  static_cast<long long>(size_before) - static_cast<long long>(measured));
    }
    void expect_all_fresh() {
        expect_store_is_fresh(manifest, *model_expression);
        expect_trace_is_fresh(manifest, *model, samples);
    }
};

}

TEST_F(RichterDagArgumentUnwindingIntegrationTest, EachCallNodeOfAHelperIsOneEvaluationOfItAndOfWhatItCalls) {
    EXPECT_EQ(count_evaluations(h_expression.get()), 3u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 3u);
    EXPECT_EQ(count_size(), 19u);
    expect_all_fresh();
}

TEST_F(RichterDagArgumentUnwindingIntegrationTest, ACutInAHelperSeesTheRowsOfEveryCallNodeOfIt) {
    const bit_column x0 = input_column(0);
    const bit_column x1 = input_column(1);
    const bit_column x2 = input_column(2);
    EXPECT_EQ(read_seen_inputs(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}}),
              (std::multiset<std::vector<bit_column>>{{x0, x1}, {x2, x0}, {x0, x1}}));
}

TEST_F(RichterDagArgumentUnwindingIntegrationTest, ACutInAHelperOfAHelperSeesTheRowsOfEveryCallBelowEveryCall) {
    EXPECT_EQ(read_seen_inputs(cut{.expression = g_expression.get(), .root = g_root, .frontier = {}}),
              (std::multiset<std::vector<bit_column>>{{input_column(1)}, {input_column(0)},
                                                             {input_column(1)}}));
}

// and(x0, not(x1)) in place of s, over s's own param nodes: two nodes come, s goes, and both its parents read the new
// root; h and g each lose the one evaluation s made.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, ReplacingASharedCallTakesEveryUsageAndUnwindsItsRowsOnce) {
    write(cut{.expression = model_expression.get(), .root = s, .frontier = {}},
          make_body(3, manifest.and_definition_, 0, 1, false), 20);
    EXPECT_FALSE(model_expression->nodes.contains(s));
    const node_id written = std::get<node::call>(model_expression->nodes.at(y0).content).children[0];
    EXPECT_EQ(std::get<node::call>(model_expression->nodes.at(y1).content).children[0], written);
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 2u);
    EXPECT_EQ(read_seen_inputs(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}}),
              (std::multiset<std::vector<bit_column>>{{input_column(2), input_column(0)},
                                                             {input_column(0), input_column(1)}}));
    expect_all_fresh();
}

// The last call node of h goes with h's four nodes and g's two: the gain counts them.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, ReplacingEveryCallOfAHelperFreesItAndItsHelperWithTheirRows) {
    write(cut{.expression = model_expression.get(), .root = s, .frontier = {}},
          make_body(3, manifest.and_definition_, 0, 1, false), 20);
    write(cut{.expression = model_expression.get(), .root = u, .frontier = {}},
          make_body(3, manifest.and_definition_, 2, 0, false), 21);
    expect_all_fresh();
    write(cut{.expression = model_expression.get(), .root = t, .frontier = {}},
          make_body(3, manifest.and_definition_, 0, 1, false), 16);
    EXPECT_TRUE(manifest.syntax_store_.get_helpers().empty());
    EXPECT_EQ(count_evaluations(h_expression.get()), 0u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 0u);
    expect_all_fresh();
}

// not(b) in place of h's call of g: every evaluation of h is rewritten, and g, called no more, goes with its rows.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, ReplacingInsideAHelperRewritesTheRowsOfEveryCallOfIt) {
    const std::shared_ptr<expression> body = make_expression(2);
    body->nodes.emplace(1, node{.content = node::param{.index = 1}});
    body->nodes.emplace(2, node{.content = node::call{.definition = manifest.not_definition_, .children = {1}}});
    body->roots = {2};
    write(cut{.expression = h_expression.get(), .root = h_g_call, .frontier = {}},
          manifest.definition_maker_.make_definition("candidate", body), 17);
    EXPECT_EQ(count_evaluations(h_expression.get()), 3u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 0u);
    EXPECT_EQ(manifest.syntax_store_.get_helpers().size(), 1u);
    expect_all_fresh();
}

// The cut of y1 takes s in, but y0 still reads s: or(not(x0), x1) in place of y1 frees y1 alone, and s keeps its
// evaluation of h.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, ACallInACutThatAParentOutsideItUsesKeepsItsRows) {
    write(cut{.expression = model_expression.get(), .root = y1, .frontier = {}},
          make_body(3, manifest.or_definition_, 0, 1, true), 20);
    EXPECT_TRUE(model_expression->nodes.contains(s));
    EXPECT_EQ(count_evaluations(h_expression.get()), 3u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 3u);
    expect_all_fresh();
}

// Inlining u writes h's and and its call of g into the model over u's children: h loses u's evaluation, and g keeps
// three, one now called from the model.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, InliningOneCallOfAHelperMovesItsRowsIntoTheCaller) {
    ASSERT_TRUE(manifest.call_inliner_.try_inline_call(*model_expression, u));
    EXPECT_EQ(count_size(), 20u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 3u);
    expect_all_fresh();
}

TEST_F(RichterDagArgumentUnwindingIntegrationTest, InliningASharedCallPointsEveryUsageAtTheBody) {
    ASSERT_TRUE(manifest.call_inliner_.try_inline_call(*model_expression, s));
    const node_id written = std::get<node::call>(model_expression->nodes.at(y0).content).children[0];
    EXPECT_EQ(std::get<node::call>(model_expression->nodes.at(y1).content).children[0], written);
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    expect_all_fresh();
}

// t gives what s gives on every row: merging t into s frees t and its two params, and t's evaluation of h goes.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, MergingTwoEqualCallsUnwindsTheRowsOfTheOneFreed) {
    const std::set<dag_usage>& taken = manifest.syntax_store_.get_usages(t);
    manifest.node_merger_.merge_nodes(*model_expression, std::vector<dag_usage>(taken.begin(), taken.end()), s,
                                      manifest.evaluation_lister_.list_evaluations(model_expression.get()));
    EXPECT_EQ(count_size(), 16u);
    EXPECT_EQ(manifest.syntax_store_.get_usages(s).size(), 3u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 2u);
    expect_all_fresh();
}

TEST_F(RichterDagArgumentUnwindingIntegrationTest, ExtractingACallTakesItsRowsAlongAndInliningItBackKeepsThem) {
    const std::shared_ptr<const function_definition> extracted = manifest.cut_extractor_.try_extract_cut(
        cut{.expression = model_expression.get(), .root = u, .frontier = {}}, "k");
    ASSERT_NE(extracted, nullptr);
    EXPECT_EQ(count_evaluations(extracted->expression.get()), 1u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 3u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 3u);
    expect_all_fresh();
    const node_id k_call = std::get<node::call>(model_expression->nodes.at(y0).content).children[1];
    ASSERT_TRUE(manifest.call_inliner_.try_inline_call(*model_expression, k_call));
    EXPECT_EQ(count_evaluations(extracted->expression.get()), 0u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 3u);
    EXPECT_EQ(count_size(), 19u);
    expect_all_fresh();
}

// and(x0, x1) in place of s disagrees with it on the rows where x1 is set.
TEST_F(RichterDagArgumentUnwindingIntegrationTest, ACandidateThatDisagreesOnSomeRowsIsRefusedAndNothingChanges) {
    const std::shared_ptr<expression> body = make_expression(3);
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->nodes.emplace(2, node{.content = node::param{.index = 1}});
    body->nodes.emplace(3, node{.content = node::call{.definition = manifest.and_definition_, .children = {1, 2}}});
    body->roots = {3};
    const traced_cut traced =
        manifest.cut_reader_.read_cut(cut{.expression = model_expression.get(), .root = s, .frontier = {}});
    const std::set<dag_usage>& taken = manifest.syntax_store_.get_usages(s);
    EXPECT_FALSE(manifest.candidate_writer_.try_write_candidate(
        traced, std::vector<dag_usage>(taken.begin(), taken.end()),
        manifest.definition_maker_.make_definition("candidate", body)));
    EXPECT_EQ(count_size(), 19u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 3u);
    expect_all_fresh();
}

namespace {

// Hand-built models over three input bits, traced on all eight rows (their outputs being what they give), for the
// moves of shared syntax that only random searches reached before: helper creation and reuse, merges that could make
// a cycle, the step budget at its edge, a candidate bringing a helper, a node that is several outputs, laws over
// shared nodes, and measuring and printing such models. Every param node is its own unless a test shares it.
struct RichterDagSharingIntegrationTest : public RichterDagManifestIntegrationTest {
    richter_dag_manifest manifest{make_settings(3)};
    std::shared_ptr<expression> e = make_expression(3);
    std::shared_ptr<const function_definition> model;
    std::vector<sample> samples;

    static std::shared_ptr<expression> make_expression(size_t parameter_count) {
        return std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
    }
    node_id param(expression& into, size_t index) {
        const node_id id = manifest.id_maker_.make_id();
        into.nodes.emplace(id, node{.content = node::param{.index = index}});
        return id;
    }
    node_id call(expression& into, const std::shared_ptr<const function_definition>& definition,
                 std::vector<node_id> children) {
        const node_id id = manifest.id_maker_.make_id();
        into.nodes.emplace(id, node{.content = node::call{.definition = definition, .children = std::move(children)}});
        return id;
    }
    // f(xa, xb) = and(xor(xa, xb), not(xa)), written afresh, each param its own node: six nodes.
    node_id write_f(size_t a, size_t b) {
        const node_id first = call(*e, manifest.xor_definition_, {param(*e, a), param(*e, b)});
        const node_id second = call(*e, manifest.not_definition_, {param(*e, a)});
        return call(*e, manifest.and_definition_, {first, second});
    }
    void finish(size_t budget) {
        model = manifest.definition_maker_.make_definition("model", e);
        for (uint64_t bits = 0; bits < 8; ++bits) {
            size_t remaining_steps = k_core_default_budget;
            const std::vector<bool> inputs = make_inputs(bits, 3);
            const columns arguments{
                .row_count = 1,
                .bits = {bit_column::pack({inputs[0]}), bit_column::pack({inputs[1]}), bit_column::pack({inputs[2]})}};
            const std::unique_ptr<evaluation> evaluated =
                manifest.tracing_evaluator_.evaluate(e, arguments, remaining_steps);
            std::vector<bool> outputs;
            for (const node_id root : e->roots)
                outputs.push_back(manifest.bit_reader_.read_bit(evaluated->records.at(root).outputs, 0));
            samples.push_back(sample{.inputs = inputs, .outputs = outputs});
        }
        ASSERT_TRUE(manifest.model_tracer_.trace_model(*model, samples, budget));
        manifest.model_indexer_.index_model(*e);
        manifest.vocabulary_store_.set_definitions(manifest.primitives_);
        expect_all_fresh();
    }
    size_t count_size() {
        return manifest.size_counter_.count_size(*e);
    }
    // The most steps any trace record of the model took.
    size_t find_most_steps() {
        size_t most = 0;
        for (record& root : manifest.trace_.get_records()) most = std::max(most, manifest.trace_.get_steps(root));
        return most;
    }
    std::vector<dag_usage> list_usages(node_id id) const {
        const std::set<dag_usage>& usages = manifest.syntax_store_.get_usages(id);
        return std::vector<dag_usage>(usages.begin(), usages.end());
    }
    // A definition of `parameter_count` params whose body the caller fills.
    std::shared_ptr<const function_definition> make_body_definition(const std::string& name,
                                                                    const std::shared_ptr<expression>& body) {
        return manifest.definition_maker_.make_definition(name, body);
    }
    // h(a, b) = and(a, not(b)) over its own params, or f's body, as a definition of two params.
    std::shared_ptr<const function_definition> make_helper(const std::string& name, bool as_f) {
        const std::shared_ptr<expression> body = make_expression(2);
        const node_id a = param(*body, 0);
        const node_id b = param(*body, 1);
        const node_id root = as_f ? call(*body, manifest.and_definition_,
                                         {call(*body, manifest.xor_definition_, {a, b}),
                                          call(*body, manifest.not_definition_, {param(*body, 0)})})
                                  : call(*body, manifest.and_definition_,
                                         {a, call(*body, manifest.not_definition_, {b})});
        body->roots = {root};
        return make_body_definition(name, body);
    }
    // A candidate of the model's three params whose body is one call of `called` on params `first` and `second`.
    std::shared_ptr<const function_definition> make_call_candidate(
        const std::shared_ptr<const function_definition>& called, size_t first, size_t second) {
        const std::shared_ptr<expression> body = make_expression(3);
        body->nodes.emplace(1, node{.content = node::param{.index = first}});
        body->nodes.emplace(2, node{.content = node::param{.index = second}});
        body->nodes.emplace(3, node{.content = node::call{.definition = called, .children = {1, 2}}});
        body->roots = {3};
        return make_body_definition("candidate", body);
    }
    // xor(not(p<first>), p<second>) over the model's three params.
    std::shared_ptr<const function_definition> make_negated_xor(size_t first, size_t second) {
        const std::shared_ptr<expression> body = make_expression(3);
        body->nodes.emplace(1, node{.content = node::param{.index = first}});
        body->nodes.emplace(2, node{.content = node::call{.definition = manifest.not_definition_, .children = {1}}});
        body->nodes.emplace(3, node{.content = node::param{.index = second}});
        body->nodes.emplace(4, node{.content = node::call{.definition = manifest.xor_definition_, .children = {2, 3}}});
        body->roots = {4};
        return make_body_definition("candidate", body);
    }
    // Writes a candidate in place of every usage of a cut's root, checks the plan's gain, helpers counted, against the
    // size measured after, and returns the plan.
    dag_write_plan write(const cut& written, const std::shared_ptr<const function_definition>& candidate,
                         size_t size_after) {
        const traced_cut traced = manifest.cut_reader_.read_cut(written);
        const std::vector<dag_usage> usages = list_usages(written.root);
        const std::optional<dag_write_plan> planned = manifest.write_planner_.plan_write(traced, usages, *candidate);
        EXPECT_TRUE(planned.has_value());
        if (!planned.has_value()) return dag_write_plan{};
        const size_t size_before = count_size();
        EXPECT_TRUE(manifest.candidate_writer_.try_write_candidate(traced, usages, candidate));
        const size_t measured = count_size();
        EXPECT_EQ(measured, size_after);
        const dag_write_plan& plan = planned.value();
        EXPECT_EQ(static_cast<long long>(plan.freed.size() + plan.helper_nodes_freed) -
                      static_cast<long long>(plan.added + plan.helper_nodes_added),
                  static_cast<long long>(size_before) - static_cast<long long>(measured));
        expect_all_fresh();
        return plan;
    }
    // Whether the candidate fits in place of the cut's root under the trace's budget.
    bool fits(const cut& fitted, const std::shared_ptr<const function_definition>& candidate) {
        const traced_cut traced = manifest.cut_reader_.read_cut(fitted);
        return manifest.candidate_fitter_.fit_candidate(traced, list_usages(fitted.root), candidate).has_value();
    }
    void expect_all_fresh() {
        expect_store_is_fresh(manifest, *e);
        expect_trace_is_fresh(manifest, *model, samples);
        EXPECT_EQ(count_size(), manifest.syntax_store_.get_node_count());
    }
};

}

// Three copies of f over different inputs: helper creation, drawing at random, at last extracts one copy and calls it
// from another, and everything stays fresh after every try, made or not.
TEST_F(RichterDagSharingIntegrationTest, HelperCreationCallsOneCopyFromAnotherAndKeepsEverythingFresh) {
    e->roots = {write_f(0, 1), write_f(1, 2), write_f(2, 0)};
    finish(k_core_default_budget);
    ASSERT_EQ(count_size(), 18u);
    bool shared = false;
    for (size_t attempt = 0; attempt < 2000 && !shared; ++attempt) {
        manifest.helper_creator_.try_create_helper(*e);
        expect_all_fresh();
        ASSERT_FALSE(HasFailure()) << "after attempt " << attempt << "\n"
                                   << manifest.model_printer_.print_model(*model);
        for (const std::shared_ptr<const function_definition>& helper : manifest.syntax_store_.get_helpers())
            shared = shared || manifest.syntax_store_.get_callers(helper->expression.get()) == 2;
    }
    EXPECT_TRUE(shared);
}

// A helper computing f is called once, and is in the vocabulary as the searcher puts it there; reuse, drawing at
// random, at last writes a call of it in place of another copy, and only ever when that saves nodes.
TEST_F(RichterDagSharingIntegrationTest, HelperReuseCallsAHelperFromAnotherCopyOnlyWhenThatSavesNodes) {
    const std::shared_ptr<const function_definition> k = make_helper("k", true);
    e->roots = {write_f(0, 1), write_f(1, 2), call(*e, k, {param(*e, 2), param(*e, 0)})};
    finish(k_core_default_budget);
    ASSERT_EQ(count_size(), 21u);
    std::vector<std::shared_ptr<const function_definition>> vocabulary = manifest.primitives_;
    vocabulary.push_back(k);
    manifest.vocabulary_store_.set_definitions(vocabulary);
    bool reused = false;
    for (size_t attempt = 0; attempt < 2000 && !reused; ++attempt) {
        const size_t size_before = count_size();
        reused = manifest.helper_reuser_.try_reuse_helpers(*e);
        if (reused) EXPECT_LT(count_size(), size_before);
        if (!reused) EXPECT_EQ(count_size(), size_before);
        expect_all_fresh();
        ASSERT_FALSE(HasFailure()) << "after attempt " << attempt << "\n"
                                   << manifest.model_printer_.print_model(*model);
    }
    EXPECT_TRUE(reused);
    EXPECT_GE(manifest.syntax_store_.get_callers(k->expression.get()), 2u);
}

// s = xor(x0, x1) is read by y0 = and(s, not(x0)) and y1 = or(s, x2); y2 = k(x1, x2) calls k = f. A call of k in
// place of y0 reads s's params, frees y0, the `not` and its param, and leaves s to y1.
TEST_F(RichterDagSharingIntegrationTest, ACallOfAHelperInPlaceOfACutWithASharedNodeLeavesThatNode) {
    const std::shared_ptr<const function_definition> k = make_helper("k", true);
    const node_id s = call(*e, manifest.xor_definition_, {param(*e, 0), param(*e, 1)});
    const node_id y0 = call(*e, manifest.and_definition_, {s, call(*e, manifest.not_definition_, {param(*e, 0)})});
    const node_id y1 = call(*e, manifest.or_definition_, {s, param(*e, 2)});
    e->roots = {y0, y1, call(*e, k, {param(*e, 1), param(*e, 2)})};
    finish(k_core_default_budget);
    ASSERT_EQ(count_size(), 17u);
    write(cut{.expression = e.get(), .root = y0, .frontier = {}}, make_call_candidate(k, 0, 1), 15);
    EXPECT_TRUE(e->nodes.contains(s));
    EXPECT_EQ(manifest.syntax_store_.get_callers(k->expression.get()), 2u);
}

// p = and(x0, x1) and q = and(p, p) give the same bits, and q reaches p: merging either into the other must leave out
// the usages that would make a cycle. Many merges are drawn; after each, nothing is stale and nothing reaches itself.
TEST_F(RichterDagSharingIntegrationTest, MergesBetweenANodeAndOneAboveItWithEqualBitsNeverMakeACycle) {
    const node_id p = call(*e, manifest.and_definition_, {param(*e, 0), param(*e, 1)});
    const node_id q = call(*e, manifest.and_definition_, {p, p});
    e->roots = {q, call(*e, manifest.or_definition_, {p, param(*e, 2)})};
    finish(k_core_default_budget);
    std::vector<evaluation*> evaluations;
    for (const auto& [found, root] : manifest.evaluation_lister_.list_evaluations(e.get()))
        evaluations.push_back(found);
    const std::vector<node_id> partners = manifest.merge_partner_finder_.find_partners(*e, p, evaluations);
    ASSERT_NE(std::find(partners.begin(), partners.end(), q), partners.end());
    size_t changes = 0;
    for (size_t attempt = 0; attempt < 300; ++attempt) {
        changes += manifest.merge_perturber_.perturb_merge(*e) ? 1 : 0;
        expect_all_fresh();
        ASSERT_FALSE(HasFailure()) << "after attempt " << attempt << "\n"
                                   << manifest.model_printer_.print_model(*model);
    }
    EXPECT_GT(changes, 0u);
}

// y0 = not(s) where s = xor(x0, x1) is also read by y1 = and(s, x0), and y2 = not(r) where r = xor(x1, x2) is read
// by nothing else. The same candidate, xor(not(a), b), fits in place of either root; the write frees s's steps in no
// row, as s stays, but frees r's. So y0 needs one step of slack more than y2.
TEST_F(RichterDagSharingIntegrationTest, AWriteIsNotRefundedTheStepsOfANodeOfTheCutThatStays) {
    const node_id s = call(*e, manifest.xor_definition_, {param(*e, 0), param(*e, 1)});
    const node_id y0 = call(*e, manifest.not_definition_, {s});
    const node_id y1 = call(*e, manifest.and_definition_, {s, param(*e, 0)});
    const node_id r = call(*e, manifest.xor_definition_, {param(*e, 1), param(*e, 2)});
    const node_id y2 = call(*e, manifest.not_definition_, {r});
    e->roots = {y0, y1, y2};
    finish(k_core_default_budget);
    const size_t used = find_most_steps();
    const cut shared_cut{.expression = e.get(), .root = y0, .frontier = {}};
    const cut lone_cut{.expression = e.get(), .root = y2, .frontier = {}};
    std::optional<size_t> least_shared;
    std::optional<size_t> least_lone;
    for (size_t slack = 0; slack < 8; ++slack) {
        manifest.trace_.set_budget(used + slack);
        if (!least_shared.has_value() && fits(shared_cut, make_negated_xor(0, 1))) least_shared = slack;
        if (!least_lone.has_value() && fits(lone_cut, make_negated_xor(1, 2))) least_lone = slack;
    }
    ASSERT_TRUE(least_shared.has_value());
    ASSERT_TRUE(least_lone.has_value());
    EXPECT_EQ(least_shared.value(), least_lone.value() + 1);
    manifest.trace_.set_budget(used + least_shared.value());
    write(shared_cut, make_negated_xor(0, 1), count_size() + 1);
    EXPECT_TRUE(e->nodes.contains(s));
}

// A call of a helper nothing called yet brings its six nodes, counted in the gain; a second call brings none.
TEST_F(RichterDagSharingIntegrationTest, ACandidateCallingAHelperForTheFirstTimeBringsItsNodesInTheGain) {
    const std::shared_ptr<const function_definition> k = make_helper("k", true);
    const node_id y0 = write_f(0, 1);
    const node_id y1 = write_f(1, 2);
    e->roots = {y0, y1};
    finish(k_core_default_budget);
    ASSERT_EQ(count_size(), 12u);
    const dag_write_plan first = write(cut{.expression = e.get(), .root = y0, .frontier = {}},
                                       make_call_candidate(k, 0, 1), 15);
    EXPECT_EQ(first.helper_nodes_added, 6u);
    EXPECT_EQ(manifest.syntax_store_.get_helpers().size(), 1u);
    const dag_write_plan second = write(cut{.expression = e.get(), .root = y1, .frontier = {}},
                                        make_call_candidate(k, 1, 2), 12);
    EXPECT_EQ(second.helper_nodes_added, 0u);
    EXPECT_EQ(manifest.syntax_store_.get_callers(k->expression.get()), 2u);
    EXPECT_EQ(manifest.evaluation_lister_.list_evaluations(k->expression.get()).size(), 2u);
}

// a = and(x0, x1) is the first and second output and read by y2 = not(a): a write takes all three usages.
TEST_F(RichterDagSharingIntegrationTest, ANodeThatIsSeveralOutputsIsReplacedInEveryRootSlot) {
    const node_id a = call(*e, manifest.and_definition_, {param(*e, 0), param(*e, 1)});
    const node_id y2 = call(*e, manifest.not_definition_, {a});
    e->roots = {a, a, y2};
    finish(k_core_default_budget);
    ASSERT_EQ(count_size(), 4u);
    const std::shared_ptr<expression> body = make_expression(3);
    body->nodes.emplace(1, node{.content = node::param{.index = 1}});
    body->nodes.emplace(2, node{.content = node::param{.index = 0}});
    body->nodes.emplace(3, node{.content = node::call{.definition = manifest.and_definition_, .children = {1, 2}}});
    body->roots = {3};
    write(cut{.expression = e.get(), .root = a, .frontier = {}}, make_body_definition("candidate", body), 4);
    EXPECT_FALSE(e->nodes.contains(a));
    EXPECT_EQ(e->roots[0], e->roots[1]);
    EXPECT_EQ(std::get<node::call>(e->nodes.at(y2).content).children[0], e->roots[0]);
}

TEST_F(RichterDagSharingIntegrationTest, ANodeThatIsSeveralOutputsIsExtractedAndEveryRootSlotReadsTheCall) {
    const node_id a = call(*e, manifest.and_definition_, {param(*e, 0), param(*e, 1)});
    e->roots = {a, a, call(*e, manifest.not_definition_, {a})};
    finish(k_core_default_budget);
    ASSERT_NE(manifest.cut_extractor_.try_extract_cut(cut{.expression = e.get(), .root = a, .frontier = {}}, "k"),
              nullptr);
    EXPECT_EQ(e->roots[0], e->roots[1]);
    EXPECT_EQ(std::get<node::call>(e->nodes.at(e->roots[2]).content).children[0], e->roots[0]);
    expect_all_fresh();
}

// s = xor(x0, x1) is read twice by a = and(s, s); b = and(s, t) reads s and t, a node of the same content; m = or(n, n)
// with n = and(x0, x2). Idempotence, and(v, v) -> v, matches a with s its one input, and b with s and t its two,
// which agree; absorption, or(and(v, w), v) -> v, would cover n by its pattern on one path and take it as an input on
// the other, so it does not match m. Applied until nothing matches, idempotence leaves s as both outputs.
TEST_F(RichterDagSharingIntegrationTest, LawsOverSharedNodesMatchOnlyWhereEveryNodeIsEitherCoveredOrAnInput) {
    const node_id s = call(*e, manifest.xor_definition_, {param(*e, 0), param(*e, 1)});
    const node_id t = call(*e, manifest.xor_definition_, {param(*e, 0), param(*e, 1)});
    const node_id a = call(*e, manifest.and_definition_, {s, s});
    const node_id b = call(*e, manifest.and_definition_, {s, t});
    const node_id n = call(*e, manifest.and_definition_, {param(*e, 0), param(*e, 2)});
    const node_id m = call(*e, manifest.or_definition_, {n, n});
    e->roots = {a, b, m};
    finish(k_core_default_budget);
    const term v{.content = term::param{.index = 0}};
    const term w{.content = term::param{.index = 1}};
    const law idempotence{.pattern = term{.content = term::call{.definition = manifest.and_definition_,
                                                                 .children = {v, v}}},
                          .rewrite = v};
    const term both{.content = term::call{.definition = manifest.and_definition_, .children = {v, w}}};
    const law absorption{.pattern = term{.content = term::call{.definition = manifest.or_definition_,
                                                                .children = {both, v}}},
                         .rewrite = v};
    const std::optional<law_match> at_a = manifest.law_matcher_.match_law(*e, a, idempotence);
    ASSERT_TRUE(at_a.has_value());
    EXPECT_EQ(at_a.value().cut.frontier, (std::vector<node_id>{s}));
    const std::optional<law_match> at_b = manifest.law_matcher_.match_law(*e, b, idempotence);
    ASSERT_TRUE(at_b.has_value());
    EXPECT_EQ(at_b.value().cut.frontier, (std::vector<node_id>{s, t}));
    EXPECT_FALSE(manifest.law_matcher_.match_law(*e, m, absorption).has_value());
    for (size_t attempt = 0; attempt < 200 && (e->nodes.contains(a) || e->nodes.contains(b)); ++attempt) {
        manifest.law_applier_.try_apply_law(*e, idempotence);
        expect_all_fresh();
        ASSERT_FALSE(HasFailure()) << "after attempt " << attempt << "\n"
                                   << manifest.model_printer_.print_model(*model);
    }
    EXPECT_EQ(e->roots[0], s);
    EXPECT_EQ(e->roots[1], s);
    EXPECT_FALSE(e->nodes.contains(t));
}

// s = h(x0, x1), with h(a, b) = and(a, not(b)), is read by y0 = or(s, x2) and y1 = not(s). The accuracy measurer runs
// the model with its helper on all rows at once; one output flipped in the samples is one wrong bit in that row.
TEST_F(RichterDagSharingIntegrationTest, AModelWithASharedCallOfAHelperIsMeasuredRowByRowAndBitByBit) {
    const std::shared_ptr<const function_definition> h = make_helper("h", false);
    const node_id s = call(*e, h, {param(*e, 0), param(*e, 1)});
    e->roots = {call(*e, manifest.or_definition_, {s, param(*e, 2)}), call(*e, manifest.not_definition_, {s})};
    finish(k_core_default_budget);
    for (const sample& row : samples) {
        const bool given = row.inputs[0] && !row.inputs[1];
        ASSERT_EQ(row.outputs, (std::vector<bool>{given || row.inputs[2], !given}));
    }
    EXPECT_EQ(manifest.accuracy_measurer_.measure_accuracy(*model, samples),
              (accuracy{.bits = 1.0,
                        .rows = 1.0,
                        .wrong_bits_by_row = std::vector<size_t>(8, 0),
                        .wrong_rows_by_bit = {0, 0}}));
    std::vector<sample> flipped = samples;
    flipped[5].outputs[1] = !flipped[5].outputs[1];
    std::vector<size_t> wrong(8, 0);
    wrong[5] = 1;
    EXPECT_EQ(manifest.accuracy_measurer_.measure_accuracy(*model, flipped),
              (accuracy{.bits = 15.0 / 16.0, .rows = 7.0 / 8.0, .wrong_bits_by_row = wrong,
                        .wrong_rows_by_bit = {0, 1}}));
}

TEST_F(RichterDagSharingIntegrationTest, AModelWithASharedCallOfAHelperPrintsTheCallOnceAndTheHelperAfter) {
    const std::shared_ptr<const function_definition> h = make_helper("h", false);
    const node_id s = call(*e, h, {param(*e, 0), param(*e, 1)});
    e->roots = {call(*e, manifest.or_definition_, {s, param(*e, 2)}), call(*e, manifest.not_definition_, {s})};
    finish(k_core_default_budget);
    EXPECT_EQ(manifest.model_printer_.print_model(*model),
              "s0 = h(x0, x1)\ny0 = or(s0, x2)\ny1 = not(s0)\nh(x0, x1) = and(x0, not(x1))\n");
}
