#ifndef CONSTRUCTIVE_MODEL_SYNTHESIZER_HPP
#define CONSTRUCTIVE_MODEL_SYNTHESIZER_HPP

#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/sample.hpp"
#include "value_objects/wire_graph_node.hpp"

// How many wires a reduct may have, and how many of the newest built wires the inputs are joined by to find reducts
// among, unless the caller says otherwise.
inline constexpr size_t k_core_default_max_reduct_size = 5;
inline constexpr size_t k_core_default_reduct_pool_nodes = 24;

// Synthesizes a start model one output at a time, easiest first, each output built on the wires made before it. The
// wires are the inputs, then every node of the outputs built so far, in the order they were made. The pool to choose
// from is the newest built wires, newest first, then the inputs. The output built next is the one with the smallest
// reduct in the pool, a set of wires that determines it, at most as many as it may have, sets of the newest wires
// tried first; it is built from the rows of its reduct's wires alone: every registered synthesizer proposes a function
// of them, and the smallest that fits every row within the budget is kept. Its nodes become wires, but a node giving
// the same bits on the rows as a wire made before is that wire, so the model shares what its outputs compute alike.
// A function of a few wires is pinned down by the rows once they hold every combination of those wires, which is how
// the model comes to generalize. When no output left has a small enough reduct, the first of them is built from every
// input. Returns null when no candidate fits some output.
template<typename IDeduplicate, typename ICollectCandidates, typename ITransposeExamples, typename IFitColumns,
         typename ICountSize, typename IFindReduct, typename IEvaluateColumns, typename IWriteGraph,
         typename IMakeDefinition>
struct constructive_model_synthesizer {
    constructive_model_synthesizer(IDeduplicate& deduplicate, ICollectCandidates& collect_candidates,
                                   ITransposeExamples& transpose_examples, IFitColumns& fit_columns,
                                   ICountSize& count_size, IFindReduct& find_reduct,
                                   IEvaluateColumns& evaluate_columns, IWriteGraph& write_graph,
                                   IMakeDefinition& make_definition,
                                   size_t max_reduct_size = k_core_default_max_reduct_size,
                                   size_t pool_nodes = k_core_default_reduct_pool_nodes);
    std::shared_ptr<const function_definition> synthesize_model(const std::vector<sample>& samples, size_t budget);
private:
    // The wires made so far: each one's syntax and the bits it gives on the rows, and the first wire giving each bits.
    struct wire_set {
        std::vector<wire_graph_node> nodes;
        std::vector<bit_column> columns;
        std::map<bit_column, size_t> by_column;
    };

    // The output not yet built with the smallest reduct in the pool, and the reduct as wire indices; or the first such
    // output with every input when none has a small enough reduct.
    std::pair<size_t, std::vector<size_t>> find_easiest(const wire_set& wires, size_t input_count,
                                                        const std::vector<bit_column>& outputs,
                                                        const std::vector<std::optional<size_t>>& roots) const;
    // The smallest candidate over the reduct's wires that fits every row, or null.
    std::shared_ptr<const function_definition> synthesize_output(const wire_set& wires,
                                                                 const std::vector<size_t>& reduct,
                                                                 const bit_column& output, size_t budget);
    // Adds the kept candidate's node `id` and every node below it as wires, a node that gives a wire's bits being that
    // wire, and gives its wire. Recursive: one level per node below.
    static size_t add_wire(wire_set& wires, const expression& e, node_id id, const std::vector<size_t>& reduct,
                           const std::map<node_id, bit_column>& evaluated);

    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    ITransposeExamples& transpose_examples_;
    IFitColumns& fit_columns_;
    ICountSize& count_size_;
    IFindReduct& find_reduct_;
    IEvaluateColumns& evaluate_columns_;
    IWriteGraph& write_graph_;
    IMakeDefinition& make_definition_;
    size_t max_reduct_size_;
    size_t pool_nodes_;
};

#define CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE                                                                      \
    template<typename IDeduplicate, typename ICollectCandidates, typename ITransposeExamples, typename IFitColumns,   \
             typename ICountSize, typename IFindReduct, typename IEvaluateColumns, typename IWriteGraph,             \
             typename IMakeDefinition>
#define CONSTRUCTIVE_MODEL_SYNTHESIZER                                                                               \
    constructive_model_synthesizer<IDeduplicate, ICollectCandidates, ITransposeExamples, IFitColumns, ICountSize,   \
                                   IFindReduct, IEvaluateColumns, IWriteGraph, IMakeDefinition>

CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE
CONSTRUCTIVE_MODEL_SYNTHESIZER::constructive_model_synthesizer(
    IDeduplicate& deduplicate, ICollectCandidates& collect_candidates, ITransposeExamples& transpose_examples,
    IFitColumns& fit_columns, ICountSize& count_size, IFindReduct& find_reduct, IEvaluateColumns& evaluate_columns,
    IWriteGraph& write_graph, IMakeDefinition& make_definition, size_t max_reduct_size, size_t pool_nodes)
    : deduplicate_(deduplicate)
    , collect_candidates_(collect_candidates)
    , transpose_examples_(transpose_examples)
    , fit_columns_(fit_columns)
    , count_size_(count_size)
    , find_reduct_(find_reduct)
    , evaluate_columns_(evaluate_columns)
    , write_graph_(write_graph)
    , make_definition_(make_definition)
    , max_reduct_size_(max_reduct_size)
    , pool_nodes_(pool_nodes) {}

CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> CONSTRUCTIVE_MODEL_SYNTHESIZER::synthesize_model(
    const std::vector<sample>& samples, size_t budget) {
    if (samples.empty()) return nullptr;
    const size_t input_count = samples.front().inputs.size();
    const size_t output_count = samples.front().outputs.size();
    wire_set wires{.nodes = {}, .columns = {}, .by_column = {}};
    for (size_t input = 0; input < input_count; ++input) {
        std::vector<bool> bits;
        for (const sample& seen : samples)
            bits.push_back(seen.inputs[input]);
        wires.nodes.push_back(wire_graph_node{.content = wire_graph_node::param{.index = input}});
        wires.columns.push_back(bit_column::pack(bits));
        wires.by_column.emplace(wires.columns.back(), input);
    }
    std::vector<bit_column> outputs;
    for (size_t output = 0; output < output_count; ++output) {
        std::vector<bool> bits;
        for (const sample& seen : samples)
            bits.push_back(seen.outputs[output]);
        outputs.push_back(bit_column::pack(bits));
    }
    std::vector<std::optional<size_t>> roots(output_count);
    for (size_t built = 0; built < output_count; ++built) {
        const auto [easiest, easiest_reduct] = find_easiest(wires, input_count, outputs, roots);
        const std::shared_ptr<const function_definition> kept =
            synthesize_output(wires, easiest_reduct, outputs[easiest], budget);
        if (kept == nullptr) return nullptr;
        std::vector<bit_column> arguments;
        for (const size_t wire : easiest_reduct)
            arguments.push_back(wires.columns[wire]);
        const std::map<node_id, bit_column> evaluated =
            evaluate_columns_.evaluate_columns(*kept->expression, arguments);
        roots[easiest] =
            add_wire(wires, *kept->expression, kept->expression->roots.front(), easiest_reduct, evaluated);
    }
    std::vector<size_t> written_roots;
    for (const std::optional<size_t>& root : roots)
        written_roots.push_back(root.value());
    return make_definition_.make_definition("model", write_graph_.write_graph(input_count, wires.nodes,
                                                                             written_roots));
}

CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE
std::pair<size_t, std::vector<size_t>> CONSTRUCTIVE_MODEL_SYNTHESIZER::find_easiest(
    const wire_set& wires, size_t input_count, const std::vector<bit_column>& outputs,
    const std::vector<std::optional<size_t>>& roots) const {
    std::vector<size_t> pool;
    for (size_t wire = wires.columns.size(); wire > input_count && pool.size() < pool_nodes_; --wire)
        pool.push_back(wire - 1);
    for (size_t input = 0; input < input_count; ++input)
        pool.push_back(input);
    std::vector<const bit_column*> pool_columns;
    for (const size_t wire : pool)
        pool_columns.push_back(&wires.columns[wire]);
    for (size_t size = 0; size <= max_reduct_size_; ++size) {
        for (size_t output = 0; output < outputs.size(); ++output) {
            if (roots[output].has_value()) continue;
            const std::optional<std::vector<size_t>> found =
                find_reduct_.find_reduct(pool_columns, outputs[output], size);
            if (!found.has_value()) continue;
            std::vector<size_t> reduct;
            for (const size_t index : found.value())
                reduct.push_back(pool[index]);
            return {output, reduct};
        }
    }
    size_t first = 0;
    while (roots[first].has_value())
        ++first;
    std::vector<size_t> every_input;
    for (size_t input = 0; input < input_count; ++input)
        every_input.push_back(input);
    return {first, every_input};
}

CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> CONSTRUCTIVE_MODEL_SYNTHESIZER::synthesize_output(
    const wire_set& wires, const std::vector<size_t>& reduct, const bit_column& output, size_t budget) {
    std::vector<example> rows;
    for (size_t row = 0; row < output.row_count; ++row) {
        std::vector<bool> inputs;
        for (const size_t wire : reduct)
            inputs.push_back(((wires.columns[wire].words[row / 64] >> (row % 64)) & 1) != 0);
        const bool given = ((output.words[row / 64] >> (row % 64)) & 1) != 0;
        rows.push_back(example{.inputs = std::move(inputs), .output = given});
    }
    const std::vector<example> seen_rows = deduplicate_.deduplicate(rows);
    const example_columns fitted_rows = transpose_examples_.transpose_examples(seen_rows);
    std::shared_ptr<const function_definition> kept;
    size_t smallest = std::numeric_limits<size_t>::max();
    for (const std::shared_ptr<const function_definition>& candidate :
         collect_candidates_.collect_candidates(function_signature{.parameter_count = reduct.size()}, seen_rows)) {
        if (candidate->expression == nullptr) continue;
        const size_t size = count_size_.count_size(*candidate->expression);
        if (size >= smallest) continue;
        size_t remaining_steps = budget;
        if (!fit_columns_.fit_columns(*candidate, fitted_rows, remaining_steps).has_value()) continue;
        kept = candidate;
        smallest = size;
    }
    return kept;
}

CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE
size_t CONSTRUCTIVE_MODEL_SYNTHESIZER::add_wire(wire_set& wires, const expression& e, node_id id,
                                               const std::vector<size_t>& reduct,
                                               const std::map<node_id, bit_column>& evaluated) {
    const node& held = e.nodes.at(id);
    if (const node::param* const param = std::get_if<node::param>(&held.content)) return reduct.at(param->index);
    const node::call& call = std::get<node::call>(held.content);
    std::vector<size_t> children;
    for (const node_id child : call.children)
        children.push_back(add_wire(wires, e, child, reduct, evaluated));
    const bit_column& column = evaluated.at(id);
    const auto found = wires.by_column.find(column);
    if (found != wires.by_column.end()) return found->second;
    wires.nodes.push_back(wire_graph_node{
        .content = wire_graph_node::call{.definition = call.definition, .children = std::move(children)}});
    wires.columns.push_back(column);
    wires.by_column.emplace(column, wires.nodes.size() - 1);
    return wires.nodes.size() - 1;
}

#undef CONSTRUCTIVE_MODEL_SYNTHESIZER_TEMPLATE
#undef CONSTRUCTIVE_MODEL_SYNTHESIZER

#endif
