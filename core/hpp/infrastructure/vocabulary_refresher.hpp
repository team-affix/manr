#ifndef VOCABULARY_REFRESHER_HPP
#define VOCABULARY_REFRESHER_HPP

#include <memory>
#include <utility>
#include <vector>
#include "value_objects/function_definition.hpp"

// Sets what synthesis may call to the primitives and the helpers the model has now.
template<typename IGetHelpers, typename ISetDefinitions>
struct vocabulary_refresher {
    vocabulary_refresher(IGetHelpers& get_helpers, ISetDefinitions& set_definitions,
                         std::vector<std::shared_ptr<const function_definition>> primitives);
    void refresh_vocabulary();
private:
    IGetHelpers& get_helpers_;
    ISetDefinitions& set_definitions_;
    std::vector<std::shared_ptr<const function_definition>> primitives_;
};

#define VOCABULARY_REFRESHER_TEMPLATE template<typename IGetHelpers, typename ISetDefinitions>
#define VOCABULARY_REFRESHER vocabulary_refresher<IGetHelpers, ISetDefinitions>

VOCABULARY_REFRESHER_TEMPLATE
VOCABULARY_REFRESHER::vocabulary_refresher(IGetHelpers& get_helpers, ISetDefinitions& set_definitions,
                                           std::vector<std::shared_ptr<const function_definition>> primitives)
    : get_helpers_(get_helpers)
    , set_definitions_(set_definitions)
    , primitives_(std::move(primitives)) {}

VOCABULARY_REFRESHER_TEMPLATE
void VOCABULARY_REFRESHER::refresh_vocabulary() {
    std::vector<std::shared_ptr<const function_definition>> vocabulary = primitives_;
    const std::vector<std::shared_ptr<const function_definition>>& helpers = get_helpers_.get_helpers();
    vocabulary.insert(vocabulary.end(), helpers.begin(), helpers.end());
    set_definitions_.set_definitions(std::move(vocabulary));
}

#undef VOCABULARY_REFRESHER_TEMPLATE
#undef VOCABULARY_REFRESHER

#endif
