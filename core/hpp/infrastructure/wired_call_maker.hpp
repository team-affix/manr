#ifndef WIRED_CALL_MAKER_HPP
#define WIRED_CALL_MAKER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/term.hpp"

// Makes a definition that only calls a helper, each of the helper's params handed the input the wiring names for it.
template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
struct wired_call_maker {
    wired_call_maker(IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name);
    std::shared_ptr<const function_definition> make_wired_call(std::shared_ptr<const function_definition> helper,
                                                               const std::vector<size_t>& wiring,
                                                               size_t input_count);
private:
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
};

#define WIRED_CALL_MAKER_TEMPLATE template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
#define WIRED_CALL_MAKER wired_call_maker<IWriteTerms, IMakeDefinition, IMakeName>

WIRED_CALL_MAKER_TEMPLATE
WIRED_CALL_MAKER::wired_call_maker(IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name)
    : write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name) {}

WIRED_CALL_MAKER_TEMPLATE
std::shared_ptr<const function_definition> WIRED_CALL_MAKER::make_wired_call(
    std::shared_ptr<const function_definition> helper, const std::vector<size_t>& wiring, size_t input_count) {
    std::vector<term> children;
    for (const size_t input : wiring)
        children.push_back(term{.content = term::param{.index = input}});
    const term call{.content = term::call{.definition = std::move(helper), .children = std::move(children)}};
    return make_definition_.make_definition(make_name_.make_name(), write_terms_.write_terms(input_count, {call}));
}

#undef WIRED_CALL_MAKER_TEMPLATE
#undef WIRED_CALL_MAKER

#endif
