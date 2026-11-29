#ifndef PW_COMBINED_PROPOSER_HPP
#define PW_COMBINED_PROPOSER_HPP

#include <cstddef>
#include <tuple>
#include <utility>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/pw_data_point.hpp"

// Fans `propose_hypotheses` out to every injected hypothesis source in order. Mirrors `combined_detector`.
template<typename... IHypothesisSources>
struct pw_combined_proposer {
    pw_combined_proposer(IHypothesisSources&... sources);
    void propose_hypotheses(const std::vector<pw_data_point>& points, std::vector<const expr*>& out);
private:
    template<size_t... Indices>
    void propose_each(std::index_sequence<Indices...>,
                      const std::vector<pw_data_point>& points,
                      std::vector<const expr*>& out);

    std::tuple<IHypothesisSources&...> sources_;
};

#define PW_COMBINED_PROPOSER_TEMPLATE template<typename... IHypothesisSources>
#define PW_COMBINED_PROPOSER          pw_combined_proposer<IHypothesisSources...>

PW_COMBINED_PROPOSER_TEMPLATE PW_COMBINED_PROPOSER::pw_combined_proposer(IHypothesisSources&... sources)
    : sources_(sources...) {}

PW_COMBINED_PROPOSER_TEMPLATE void PW_COMBINED_PROPOSER::propose_hypotheses(
    const std::vector<pw_data_point>& points, std::vector<const expr*>& out) {
    propose_each(std::index_sequence_for<IHypothesisSources...>{}, points, out);
}

PW_COMBINED_PROPOSER_TEMPLATE
template<size_t... Indices>
void PW_COMBINED_PROPOSER::propose_each(
    std::index_sequence<Indices...>, const std::vector<pw_data_point>& points, std::vector<const expr*>& out) {
    (std::get<Indices>(sources_).propose_hypotheses(points, out), ...);
}

#undef PW_COMBINED_PROPOSER
#undef PW_COMBINED_PROPOSER_TEMPLATE

#endif
