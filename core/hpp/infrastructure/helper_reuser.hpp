#ifndef HELPER_REUSER_HPP
#define HELPER_REUSER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// How many cuts one helper reuse may try the model's helpers on, unless the caller says otherwise.
inline constexpr size_t k_core_default_reuse_cuts = 32;

// Tries the helpers the model already has on many cuts drawn from anywhere in it: a helper that earned its place once
// is likelier than a new term to fit elsewhere too. For each cut, what its synthesizer proposes from the rows the cut
// sees (calls of the helpers) is tried in order, and the first whose call is smaller than the cut is written there;
// so every write shrinks the model. Returns whether the model changed.
template<typename IGetHelpers, typename IMakeCut, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,
         typename ISynthesize,
         typename IFindGain, typename ITryWriteCandidate>
struct helper_reuser {
    helper_reuser(IGetHelpers& get_helpers, IMakeCut& make_cut, IReadCut& read_cut,
                  ITransposeColumns& transpose_columns, IDeduplicate& deduplicate,
                  ISynthesize& synthesize, IFindGain& find_gain, ITryWriteCandidate& try_write_candidate,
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

#define HELPER_REUSER_TEMPLATE                                                                                       \
    template<typename IGetHelpers, typename IMakeCut, typename IReadCut, typename ITransposeColumns,                 \
             typename IDeduplicate, typename ISynthesize, typename IFindGain, typename ITryWriteCandidate>
#define HELPER_REUSER                                                                                                \
    helper_reuser<IGetHelpers, IMakeCut, IReadCut, ITransposeColumns, IDeduplicate, ISynthesize, IFindGain,          \
                  ITryWriteCandidate>

HELPER_REUSER_TEMPLATE
HELPER_REUSER::helper_reuser(IGetHelpers& get_helpers, IMakeCut& make_cut, IReadCut& read_cut,
                             ITransposeColumns& transpose_columns, IDeduplicate& deduplicate,
                             ISynthesize& synthesize, IFindGain& find_gain, ITryWriteCandidate& try_write_candidate,
                             size_t cut_count)
    : get_helpers_(get_helpers)
    , make_cut_(make_cut)
    , read_cut_(read_cut)
    , transpose_columns_(transpose_columns)
    , deduplicate_(deduplicate)
    , synthesize_(synthesize)
    , find_gain_(find_gain)
    , try_write_candidate_(try_write_candidate)
    , cut_count_(cut_count) {}

HELPER_REUSER_TEMPLATE
bool HELPER_REUSER::try_reuse_helpers(expression& model) {
    if (get_helpers_.get_helpers().empty()) return false;
    bool changed = false;
    for (size_t tried = 0; tried < cut_count_; ++tried) {
        const std::optional<cut> made = make_cut_.make_cut(model);
        if (!made.has_value()) continue;
        const traced_cut traced = read_cut_.read_cut(made.value());
        if (traced.rows.empty()) continue;
        std::vector<example> rows;
        for (const cut_row& row : traced.rows) {
            const std::vector<example> transposed = transpose_columns_.transpose_columns(row.seen);
            rows.insert(rows.end(), transposed.begin(), transposed.end());
        }
        const std::vector<std::shared_ptr<const function_definition>> candidates =
            synthesize_.synthesize(traced.signature, deduplicate_.deduplicate(rows));
        for (const std::shared_ptr<const function_definition>& candidate : candidates) {
            const std::optional<long long> gain = find_gain_.find_gain(traced, *candidate);
            const bool shrinks = gain.has_value() && gain.value() > 0;
            if (!shrinks || !try_write_candidate_.try_write_candidate(traced, candidate)) continue;
            changed = true;
            break;
        }
    }
    return changed;
}

#undef HELPER_REUSER_TEMPLATE
#undef HELPER_REUSER

#endif
