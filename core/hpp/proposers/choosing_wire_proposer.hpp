#ifndef CHOOSING_WIRE_PROPOSER_HPP
#define CHOOSING_WIRE_PROPOSER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"
#include "debug_assert.hpp"

// How often, in thousandths, the choosing wire proposer keeps a cut's own wires, unless the caller says otherwise.
inline constexpr size_t k_core_default_own_wires_permille = 500;

// Proposes the wires a cut is read with, every step a choice. First, whether the cut keeps its own wires (then it
// proposes nothing) or is rewired, with the odds in thousandths the caller gives. A rewiring is built one wire at a
// time, each a choice among the candidates that separate two rows the wires chosen so far (and the expression's
// arguments, if the cut reads them) leave together but the cut's output tells apart: no other candidate can help the
// set suffice. A candidate is likelier the more it tells of the output beyond the wires chosen, as it is weighed, and
// even one that tells nothing yet separates such rows has its chance. Candidates whose columns tell the same are
// weighed once, and each has the odds of that weight. Once no candidate separates any, the set
// suffices, and its wires that are not needed are left out one at a time, each a choice among those whose leaving the
// rest still suffices, until none is left to drop. The set proposed keeps the candidates' order. Building ends, since
// every wire chosen splits a group of rows, and the cut's own wires are among the candidates and suffice.
template<typename IChooseOdds, typename IJoinColumns, typename IGroupColumns, typename IWeighWires,
         typename ITestSufficiency>
struct choosing_wire_proposer {
    choosing_wire_proposer(IChooseOdds& choose_odds, IJoinColumns& join_columns, IGroupColumns& group_columns,
                           IWeighWires& weigh_wires, ITestSufficiency& test_sufficiency,
                           size_t own_permille = k_core_default_own_wires_permille);
    std::vector<std::vector<node_id>> propose_wires(const wire_request& request);
private:
    // The odds of the candidate that tells most of the output; one that tells nothing yet has odds 1.
    static constexpr size_t k_resolution = 1000;

    IChooseOdds& choose_odds_;
    IJoinColumns& join_columns_;
    IGroupColumns& group_columns_;
    IWeighWires& weigh_wires_;
    ITestSufficiency& test_sufficiency_;
    size_t own_permille_;
};

#define CHOOSING_WIRE_PROPOSER_TEMPLATE                                                                              \
    template<typename IChooseOdds, typename IJoinColumns, typename IGroupColumns, typename IWeighWires,             \
             typename ITestSufficiency>
#define CHOOSING_WIRE_PROPOSER                                                                                       \
    choosing_wire_proposer<IChooseOdds, IJoinColumns, IGroupColumns, IWeighWires, ITestSufficiency>

CHOOSING_WIRE_PROPOSER_TEMPLATE
CHOOSING_WIRE_PROPOSER::choosing_wire_proposer(IChooseOdds& choose_odds, IJoinColumns& join_columns,
                                               IGroupColumns& group_columns, IWeighWires& weigh_wires,
                                               ITestSufficiency& test_sufficiency, size_t own_permille)
    : choose_odds_(choose_odds)
    , join_columns_(join_columns)
    , group_columns_(group_columns)
    , weigh_wires_(weigh_wires)
    , test_sufficiency_(test_sufficiency)
    , own_permille_(own_permille) {}

CHOOSING_WIRE_PROPOSER_TEMPLATE
std::vector<std::vector<node_id>> CHOOSING_WIRE_PROPOSER::propose_wires(const wire_request& request) {
    DEBUG_ASSERT(own_permille_ <= 1000);
    const std::vector<cut_row>& rows = *request.rows;
    const std::vector<node_id>& candidates = *request.candidates;
    if (rows.empty() || candidates.empty()) return {};
    const bool own = choose_odds_.choose_odds({own_permille_, 1000 - own_permille_}) == 0;
    if (own) return {};
    std::vector<const bit_column*> parts(rows.size());
    for (size_t index = 0; index < rows.size(); ++index)
        parts[index] = &rows[index].seen.output;
    const bit_column output = join_columns_.join_columns(parts);
    std::vector<bit_column> columns;
    for (const node_id candidate : candidates) {
        for (size_t index = 0; index < rows.size(); ++index)
            parts[index] = &rows[index].evaluation->records.at(candidate).outputs;
        columns.push_back(join_columns_.join_columns(parts));
    }
    const size_t argument_count = request.reads_arguments ? rows.front().evaluation->arguments.bits.size() : 0;
    std::vector<bit_column> arguments;
    for (size_t argument = 0; argument < argument_count; ++argument) {
        for (size_t index = 0; index < rows.size(); ++index)
            parts[index] = &rows[index].evaluation->arguments.bits.at(argument);
        arguments.push_back(join_columns_.join_columns(parts));
    }
    std::vector<const bit_column*> given;
    for (const bit_column& column : arguments)
        given.push_back(&column);
    // The candidates weighed: the first of each group of columns that tell the same, for all of its group, and only
    // while it separates rows, since one that separates none once never does again, the groups only getting finer.
    const std::vector<size_t> groups = group_columns_.group_columns(columns);
    std::vector<size_t> weighed;
    for (size_t index = 0; index < columns.size(); ++index)
        if (groups[index] == index) weighed.push_back(index);
    std::vector<size_t> chosen;
    while (true) {
        std::vector<const bit_column*> pointed;
        for (const size_t index : weighed)
            pointed.push_back(&columns[index]);
        const std::vector<std::optional<double>> weights = weigh_wires_.weigh_wires(given, pointed, output);
        double most = 0.0;
        for (const std::optional<double>& weight : weights)
            most = std::max(most, weight.value_or(0.0));
        std::vector<size_t> group_odds(columns.size(), 0);
        std::vector<size_t> separating;
        for (size_t place = 0; place < weights.size(); ++place) {
            if (!weights[place].has_value()) continue;
            separating.push_back(weighed[place]);
            const double share = most > 0.0 ? weights[place].value() / most : 0.0;
            group_odds[weighed[place]] = 1 + static_cast<size_t>(share * static_cast<double>(k_resolution));
        }
        if (separating.empty()) break;
        weighed = separating;
        std::vector<size_t> odds(columns.size());
        for (size_t index = 0; index < columns.size(); ++index)
            odds[index] = group_odds[groups[index]];
        const size_t taken = choose_odds_.choose_odds(odds);
        chosen.push_back(taken);
        given.push_back(&columns[taken]);
    }
    std::sort(chosen.begin(), chosen.end());
    while (true) {
        // Which wires may be left out, the rest still sufficing.
        std::vector<size_t> odds(chosen.size(), 0);
        bool droppable = false;
        for (size_t place = 0; place < chosen.size(); ++place) {
            std::vector<node_id> rest;
            for (size_t other = 0; other < chosen.size(); ++other)
                if (other != place) rest.push_back(candidates[chosen[other]]);
            if (!test_sufficiency_.test_sufficiency(request, rest)) continue;
            odds[place] = 1;
            droppable = true;
        }
        if (!droppable) break;
        chosen.erase(chosen.begin() + static_cast<std::ptrdiff_t>(choose_odds_.choose_odds(odds)));
    }
    std::vector<node_id> wires;
    for (const size_t index : chosen)
        wires.push_back(candidates[index]);
    DEBUG_ASSERT(test_sufficiency_.test_sufficiency(request, wires));
    return {wires};
}

#undef CHOOSING_WIRE_PROPOSER_TEMPLATE
#undef CHOOSING_WIRE_PROPOSER

#endif
