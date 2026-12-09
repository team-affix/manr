#ifndef DEFAULT_PARTIAL_MAKER_HPP
#define DEFAULT_PARTIAL_MAKER_HPP

#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include "infrastructure/default_partial_callable.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Makes `partial` for one function type and one count of captured arguments: it takes a function of that type and
// its first arguments, and returns the function of the rest. Signatures are monomorphic, so each use gets its own
// definition.
template<typename IInternType, typename IMakePrimitive>
struct default_partial_maker {
    default_partial_maker(IInternType& intern_type, IMakePrimitive& make_primitive);
    std::shared_ptr<const function_definition> make_partial(const type* applied_type, size_t captured_count) const;
private:
    IInternType& intern_type_;
    IMakePrimitive& make_primitive_;
};

#define DEFAULT_PARTIAL_MAKER_TEMPLATE template<typename IInternType, typename IMakePrimitive>
#define DEFAULT_PARTIAL_MAKER default_partial_maker<IInternType, IMakePrimitive>

DEFAULT_PARTIAL_MAKER_TEMPLATE
DEFAULT_PARTIAL_MAKER::default_partial_maker(IInternType& intern_type, IMakePrimitive& make_primitive)
    : intern_type_(intern_type)
    , make_primitive_(make_primitive) {}

DEFAULT_PARTIAL_MAKER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_PARTIAL_MAKER::make_partial(const type* applied_type,
                                                                       size_t captured_count) const {
    const function_signature& applied = std::get<function_signature>(applied_type->content);
    function_signature partial{.parameter_types = {applied_type}, .return_type = nullptr};
    function_signature rest{.parameter_types = {}, .return_type = applied.return_type};
    for (size_t parameter = 0; parameter < applied.parameter_types.size(); ++parameter) {
        if (parameter < captured_count) {
            partial.parameter_types.push_back(applied.parameter_types[parameter]);
            continue;
        }
        rest.parameter_types.push_back(applied.parameter_types[parameter]);
    }
    partial.return_type = intern_type_.intern(type{.content = rest});
    return make_primitive_.make_primitive("partial", intern_type_.intern(type{.content = partial}),
                                          default_partial_callable(captured_count));
}

#undef DEFAULT_PARTIAL_MAKER_TEMPLATE
#undef DEFAULT_PARTIAL_MAKER

#endif
