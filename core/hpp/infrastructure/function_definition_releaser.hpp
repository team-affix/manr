#ifndef FUNCTION_DEFINITION_RELEASER_HPP
#define FUNCTION_DEFINITION_RELEASER_HPP

#include "value_objects/function_definition.hpp"

// The deleter of every body definition: removes it from the body table, then frees it.
template<typename IEraseBody>
struct function_definition_releaser {
    IEraseBody* erase_body_;
    void operator()(const function_definition* released) const;
};

#define FUNCTION_DEFINITION_RELEASER_TEMPLATE template<typename IEraseBody>
#define FUNCTION_DEFINITION_RELEASER function_definition_releaser<IEraseBody>

FUNCTION_DEFINITION_RELEASER_TEMPLATE
void FUNCTION_DEFINITION_RELEASER::operator()(const function_definition* released) const {
    erase_body_->erase(released);
    delete released;
}

#undef FUNCTION_DEFINITION_RELEASER_TEMPLATE
#undef FUNCTION_DEFINITION_RELEASER

#endif
