#ifndef DAG_HELPER_REUSER_HPP
#define DAG_HELPER_REUSER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include "infrastructure/helper_reuser.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Tries the helpers a model of shared syntax already has on many cuts drawn from anywhere in it: a helper that earned
// its place once is likelier than a new term to fit elsewhere too. For each cut, what its synthesizer proposes from
// the rows the cut sees (calls of the helpers) is tried in order, and the first that saves nodes in place of the cut's
// chosen usages is written there; so every write shrinks the model. Returns whether the model changed.
template<typename IGetHelpers, typename IMakeCut, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,
         typename ISynthesize, typename IFindGain, typename ITryWriteCandidate>
struct dag_helper_reuser {
    dag_helper_reuser(IGetHelpers& get_helpers, IMakeCut& make_cut, IReadCut& read_cut,
                      ITransposeColumns& transpose_columns, IDeduplicate& deduplicate, ISynthesize& synthesize,
                      IFindGain& find_gain, ITryWriteCandidate& try_write_candidate,
                      size_t cut_count = k_core_default_reuse_cuts);
    bool try_reuse_helpers(expression& model);
private:
    IGetHelpers& get_helpers_;
    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    ITransposeColumns& transpose_columns_;
    IDeduplicate& deduplicate_;
    ISynthesize& synthesize_;
    IFindGain& find_gain_;
    ITryWriteCandidate& try_write_candidate_;
    size_t cut_count_;
};

#define DAG_HELPER_REUSER_TEMPLATE                                                                                   \
    template<typename IGetHelpers, typename IMakeCut, typename IReadCut, typename ITransposeColumns,                 \
             typename IDeduplicate, typename ISynthesize, typename IFindGain, typename ITryWriteCandidate>
#define DAG_HELPER_REUSER                                                                                            \
    dag_helper_reuser<IGetHelpers, IMakeCut, IReadCut, ITransposeColumns, IDeduplicate, ISynthesize, IFindGain,      \
                      ITryWriteCandidate>

DAG_HELPER_REUSER_TEMPLATE
DAG_HELPER_REUSER::dag_helper_reuser(IGetHelpers& get_helpers, IMakeCut& make_cut, IReadCut& read_cut,
                                     ITransposeColumns& transpose_columns, IDeduplicate& deduplicate,
                                     ISynthesize& synthesize, IFindGain& find_gain,
                                     ITryWriteCandidate& try_write_candidate, size_t cut_count)
    : get_helpers_(get_helpers)
    , make_cut_(make_cut)
    , read_cut_(read_cut)
    , transpose_columns_(transpose_columns)
    , deduplicate_(deduplicate)
    , synthesize_(synthesize)
    , find_gain_(find_gain)
    , try_write_candidate_(try_write_candidate)
    , cut_count_(cut_count) {}

DAG_HELPER_REUSER_TEMPLATE
bool DAG_HELPER_REUSER::try_reuse_helpers(expression& model) {
    if (get_helpers_.get_helpers().empty()) return false;
    bool changed = false;
    for (size_t tried = 0; tried < cut_count_; ++tried) {
        const std::optional<dag_cut> made = make_cut_.make_cut(model);
        if (!made.has_value()) continue;
        const traced_cut traced = read_cut_.read_cut(made.value().cut);
        if (traced.rows.empty()) continue;
        std::vector<example> rows;
        for (const cut_row& row : traced.rows) {
            const std::vector<example> transposed = transpose_columns_.transpose_columns(row.seen);
            rows.insert(rows.end(), transposed.begin(), transposed.end());
        }
        const std::vector<std::shared_ptr<const function_definition>> candidates =
            synthesize_.synthesize(traced.signature, deduplicate_.deduplicate(rows));
        for (const std::shared_ptr<const function_definition>& candidate : candidates) {
            const std::optional<long long> gain = find_gain_.find_gain(traced, made.value().usages, *candidate);
            const bool shrinks = gain.has_value() && gain.value() > 0;
            if (!shrinks) continue;
            if (!try_write_candidate_.try_write_candidate(traced, made.value().usages, candidate)) continue;
            changed = true;
            break;
        }
    }
    return changed;
}

#undef DAG_HELPER_REUSER_TEMPLATE
#undef DAG_HELPER_REUSER

#endif
