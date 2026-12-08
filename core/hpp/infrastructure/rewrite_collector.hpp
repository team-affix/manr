#ifndef REWRITE_COLLECTOR_HPP
#define REWRITE_COLLECTOR_HPP

#include <memory>
#include <tuple>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Collects the rewrites of a cut from every rewriter it is given, in order. The rewriters share one capability, so
// they are one pack.
template<typename... IRewriteCut>
struct rewrite_collector {
    rewrite_collector(IRewriteCut&... rewriters);
    std::vector<std::shared_ptr<const function_definition>> rewrite_cut(const traced_cut& traced) const;
private:
    std::tuple<IRewriteCut&...> rewriters_;
};

#define REWRITE_COLLECTOR_TEMPLATE template<typename... IRewriteCut>
#define REWRITE_COLLECTOR rewrite_collector<IRewriteCut...>

REWRITE_COLLECTOR_TEMPLATE
REWRITE_COLLECTOR::rewrite_collector(IRewriteCut&... rewriters)
    : rewriters_(rewriters...) {}

REWRITE_COLLECTOR_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> REWRITE_COLLECTOR::rewrite_cut(
    const traced_cut& traced) const {
    using rewrites_t = std::vector<std::vector<std::shared_ptr<const function_definition>>>;
    const rewrites_t proposed =
        std::apply([&](auto&... rewriter) { return rewrites_t{rewriter.rewrite_cut(traced)...}; }, rewriters_);
    std::vector<std::shared_ptr<const function_definition>> rewrites;
    for (const std::vector<std::shared_ptr<const function_definition>>& made : proposed)
        rewrites.insert(rewrites.end(), made.begin(), made.end());
    return rewrites;
}

#undef REWRITE_COLLECTOR_TEMPLATE
#undef REWRITE_COLLECTOR

#endif
