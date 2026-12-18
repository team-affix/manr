#ifndef DAG_CUT_EXTRACTOR_HPP
#define DAG_CUT_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/step_charger.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/dag_input.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Extracts a cut of shared syntax into a helper, with no evaluation: a law, the mirror image of inlining a call. The
// cut is copied into a new helper whose params are the cut's inputs, a call of it on those inputs is written (each
// argument of the expression, if the cut reads them, read by a param node of the interior, which stays, or a new one),
// and every usage of the cut's root is pointed
// at the call, so the interior is freed. Only a cut whose interior nothing outside it uses is extracted, leaves aside:
// a param, or a call of a primitive with no children, may be used elsewhere too, and stays there while the helper has
// its own copy. In every evaluation of the expression, the freed interior's records move into a new evaluation of the
// helper on the cut's inputs there, a leaf that stays has its record copied there, and the call's record owns it,
// gives what the root gave and is charged the call's step. Each trace record then takes the steps of the records come,
// less those gone. The freed nodes' keys go and the new nodes are keyed; the call, and the nodes above it, are warmed.
// Returns the helper's definition, or null, changing nothing, when the interior is used outside the cut or a trace
// record does not have the steps the extraction adds.
template<typename IFindRegion, typename IFindSignature, typename IGetUsages, typename IListEvaluations,
         typename ICountSteps, typename IFindSlack, typename ICopyCut, typename IReadInputs, typename IWriteNode,
         typename IRedirectUsages, typename IWarmNeighbourhood, typename IUnindexColumns, typename IGetSteps,
         typename ISetSteps, typename IIndexColumns>
struct dag_cut_extractor {
    dag_cut_extractor(IFindRegion& find_region, IFindSignature& find_signature, IGetUsages& get_usages,
                      IListEvaluations& list_evaluations, ICountSteps& count_steps, IFindSlack& find_slack,
                      ICopyCut& copy_cut, IReadInputs& read_inputs, IWriteNode& write_node,
                      IRedirectUsages& redirect_usages, IWarmNeighbourhood& warm_neighbourhood,
                      IUnindexColumns& unindex_columns, IGetSteps& get_steps, ISetSteps& set_steps,
                      IIndexColumns& index_columns);
    std::shared_ptr<const function_definition> try_extract_cut(const cut& extracted, std::string name);
private:
    using set_t = std::unordered_set<node_id>;
    static bool copyable_leaf(const node& found);
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IGetUsages& get_usages_;
    IListEvaluations& list_evaluations_;
    ICountSteps& count_steps_;
    IFindSlack& find_slack_;
    ICopyCut& copy_cut_;
    IReadInputs& read_inputs_;
    IWriteNode& write_node_;
    IRedirectUsages& redirect_usages_;
    IWarmNeighbourhood& warm_neighbourhood_;
    IUnindexColumns& unindex_columns_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
    IIndexColumns& index_columns_;
};

#define DAG_CUT_EXTRACTOR_TEMPLATE                                                                                   \
    template<typename IFindRegion, typename IFindSignature, typename IGetUsages, typename IListEvaluations,          \
             typename ICountSteps, typename IFindSlack, typename ICopyCut, typename IReadInputs,                     \
             typename IWriteNode, typename IRedirectUsages, typename IWarmNeighbourhood, typename IUnindexColumns,   \
             typename IGetSteps, typename ISetSteps, typename IIndexColumns>
#define DAG_CUT_EXTRACTOR                                                                                            \
    dag_cut_extractor<IFindRegion, IFindSignature, IGetUsages, IListEvaluations, ICountSteps, IFindSlack, ICopyCut,  \
                      IReadInputs, IWriteNode, IRedirectUsages, IWarmNeighbourhood, IUnindexColumns, IGetSteps,      \
                      ISetSteps, IIndexColumns>

DAG_CUT_EXTRACTOR_TEMPLATE
DAG_CUT_EXTRACTOR::dag_cut_extractor(IFindRegion& find_region, IFindSignature& find_signature,
                                     IGetUsages& get_usages, IListEvaluations& list_evaluations,
                                     ICountSteps& count_steps, IFindSlack& find_slack, ICopyCut& copy_cut,
                                     IReadInputs& read_inputs, IWriteNode& write_node,
                                     IRedirectUsages& redirect_usages,
                                     IWarmNeighbourhood& warm_neighbourhood, IUnindexColumns& unindex_columns,
                                     IGetSteps& get_steps, ISetSteps& set_steps, IIndexColumns& index_columns)
    : find_region_(find_region)
    , find_signature_(find_signature)
    , get_usages_(get_usages)
    , list_evaluations_(list_evaluations)
    , count_steps_(count_steps)
    , find_slack_(find_slack)
    , copy_cut_(copy_cut)
    , read_inputs_(read_inputs)
    , write_node_(write_node)
    , redirect_usages_(redirect_usages)
    , warm_neighbourhood_(warm_neighbourhood)
    , unindex_columns_(unindex_columns)
    , get_steps_(get_steps)
    , set_steps_(set_steps)
    , index_columns_(index_columns) {}

DAG_CUT_EXTRACTOR_TEMPLATE
std::shared_ptr<const function_definition> DAG_CUT_EXTRACTOR::try_extract_cut(const cut& extracted,
                                                                              std::string name) {
    expression& e = *extracted.expression;
    const cut_region region = find_region_.find_region(extracted);
    const set_t interior(region.interior.begin(), region.interior.end());
    std::vector<node_id> kept;
    for (const node_id inside : region.interior) {
        if (inside == extracted.root) continue;
        bool used_outside = false;
        for (const dag_usage& usage : get_usages_.get_usages(inside))
            used_outside = used_outside || !usage.parent.has_value() || !interior.contains(usage.parent.value());
        if (!used_outside) continue;
        if (!copyable_leaf(e.nodes.at(inside))) return nullptr;
        kept.push_back(inside);
    }
    const std::vector<std::pair<evaluation*, record*>> evaluations = list_evaluations_.list_evaluations(&e);
    std::unordered_map<const record*, size_t> added_steps;
    for (const auto& [evaluated, root] : evaluations) {
        size_t added = k_call_steps;
        for (const node_id leaf : kept)
            added += count_steps_.count_steps(evaluated->records.at(leaf));
        added_steps[root] += added;
    }
    for (const auto& [root, steps] : added_steps)
        if (find_slack_.find_slack(*root) < steps) return nullptr;
    const function_signature signature = find_signature_.find_signature(extracted, region);
    const copied_cut made = copy_cut_.copy_cut(extracted, region, signature, std::move(name));
    std::vector<node_id> children;
    std::vector<std::pair<node_id, size_t>> made_params;
    for (const dag_input& input : read_inputs_.read_inputs(e, region)) {
        if (const node_id* const shared = std::get_if<node_id>(&input.source)) {
            children.push_back(*shared);
            continue;
        }
        const node::param param = std::get<node::param>(input.source);
        const node_id param_node = write_node_.write_node(e, node{.content = param});
        children.push_back(param_node);
        made_params.emplace_back(param_node, param.index);
    }
    const size_t argument_count = region.reads_arguments ? e.parameter_count : 0;
    const node_id call_node =
        write_node_.write_node(e, node{.content = node::call{.definition = made.helper, .children = children}});
    const std::set<dag_usage>& usages = get_usages_.get_usages(extracted.root);
    const std::vector<node_id> freed =
        redirect_usages_.redirect_usages(e, std::vector<dag_usage>(usages.begin(), usages.end()), call_node);
    warm_neighbourhood_.warm_neighbourhood(e, call_node);
    unindex_columns_.unindex_columns(e, freed);
    const set_t gone(freed.begin(), freed.end());
    for (const node_id freed_node : freed)
        DEBUG_ASSERT(interior.contains(freed_node));
    std::vector<evaluation*> extracted_from;
    for (const auto& [evaluated, root] : evaluations) {
        extracted_from.push_back(evaluated);
        columns inputs{.row_count = evaluated->arguments.row_count, .bits = {}};
        for (const node_id edge : region.edges)
            inputs.bits.push_back(evaluated->records.at(edge).outputs);
        for (size_t index = 0; index < argument_count; ++index)
            inputs.bits.push_back(evaluated->arguments.bits.at(index));
        std::unique_ptr<evaluation> helper_evaluation = std::make_unique<evaluation>(
            evaluation{.expression = made.helper->expression, .arguments = inputs, .records = {}, .owners = {}});
        record call{.outputs = evaluated->records.at(extracted.root).outputs, .steps = k_call_steps,
                    .evaluations = {}};
        size_t going = 0;
        for (const auto& [inside, copy] : made.copied) {
            if (!gone.contains(inside)) {
                const record& leaf = evaluated->records.at(inside);
                DEBUG_ASSERT(leaf.evaluations.empty());
                helper_evaluation->records.emplace(
                    copy, record{.outputs = leaf.outputs, .steps = leaf.steps, .evaluations = {}});
                continue;
            }
            evaluated->owners.erase(inside);
            record moved = std::move(evaluated->records.extract(inside).mapped());
            going += count_steps_.count_steps(moved);
            if (!moved.evaluations.empty()) helper_evaluation->owners.insert(copy);
            helper_evaluation->records.emplace(copy, std::move(moved));
        }
        for (size_t index = 0; index < made.edge_params.size(); ++index)
            helper_evaluation->records.emplace(made.edge_params[index],
                                               record{.outputs = inputs.bits[index], .steps = 0, .evaluations = {}});
        for (const auto& [param_node, index] : made_params)
            evaluated->records.emplace(
                param_node, record{.outputs = evaluated->arguments.bits.at(index), .steps = 0, .evaluations = {}});
        call.evaluations.push_back(std::move(helper_evaluation));
        const size_t coming = count_steps_.count_steps(call);
        evaluated->owners.insert(call_node);
        evaluated->records.emplace(call_node, std::move(call));
        set_steps_.set_steps(*root, get_steps_.get_steps(*root) + coming - going);
    }
    std::vector<node_id> created;
    for (const auto& [param_node, index] : made_params)
        created.push_back(param_node);
    created.push_back(call_node);
    index_columns_.index_columns(e, created, extracted_from);
    return made.helper;
}

// A node that may stay in the expression while the helper has its own copy: a param, or a call of a primitive with
// no children, which owns no evaluation.
DAG_CUT_EXTRACTOR_TEMPLATE
bool DAG_CUT_EXTRACTOR::copyable_leaf(const node& found) {
    const node::call* const call = std::get_if<node::call>(&found.content);
    return call == nullptr || (call->children.empty() && call->definition->expression == nullptr);
}

#undef DAG_CUT_EXTRACTOR_TEMPLATE
#undef DAG_CUT_EXTRACTOR

#endif
