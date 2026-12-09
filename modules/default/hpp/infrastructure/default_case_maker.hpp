#ifndef DEFAULT_CASE_MAKER_HPP
#define DEFAULT_CASE_MAKER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "infrastructure/default_case_callable.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Makes a lazy `case` for a key type, a number of keys and the signature its arms share: (subject, key, arm, ...,
// key, arm, default arm, arguments...). It is domain-free: keys are compared by their type's equality.
template<typename ICompareValues, typename IApplyFunction, typename IInternType, typename IMakePrimitive>
struct default_case_maker {
    default_case_maker(ICompareValues& compare_values, IApplyFunction& apply_function, IInternType& intern_type,
               IMakePrimitive& make_primitive);
    std::shared_ptr<const function_definition> make_case(const type* key_type, size_t key_count,
                                                         const function_signature& arm_signature) const;
private:
    ICompareValues& compare_values_;
    IApplyFunction& apply_function_;
    IInternType& intern_type_;
    IMakePrimitive& make_primitive_;
};

#define DEFAULT_CASE_MAKER_TEMPLATE                                                                                    \
    template<typename ICompareValues, typename IApplyFunction, typename IInternType, typename IMakePrimitive>
#define DEFAULT_CASE_MAKER default_case_maker<ICompareValues, IApplyFunction, IInternType, IMakePrimitive>

DEFAULT_CASE_MAKER_TEMPLATE
DEFAULT_CASE_MAKER::default_case_maker(ICompareValues& compare_values, IApplyFunction& apply_function,
                                       IInternType& intern_type,
                       IMakePrimitive& make_primitive)
    : compare_values_(compare_values)
    , apply_function_(apply_function)
    , intern_type_(intern_type)
    , make_primitive_(make_primitive) {}

DEFAULT_CASE_MAKER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_CASE_MAKER::make_case(const type* key_type, size_t key_count,
                                                                 const function_signature& arm_signature) const {
    const type* const arm_type = intern_type_.intern(type{.content = arm_signature});
    std::vector<const type*> parameter_types{key_type};
    for (size_t index = 0; index < key_count; ++index) {
        parameter_types.push_back(key_type);
        parameter_types.push_back(arm_type);
    }
    parameter_types.push_back(arm_type);
    parameter_types.insert(parameter_types.end(), arm_signature.parameter_types.begin(),
                           arm_signature.parameter_types.end());
    const type* const function_type = intern_type_.intern(type{.content = function_signature{
        .parameter_types = parameter_types, .return_type = arm_signature.return_type}});
    return make_primitive_.make_primitive(
        "case", function_type,
        default_case_callable<ICompareValues, IApplyFunction>(compare_values_, apply_function_, key_type, key_count,
                                                      arm_signature.parameter_types.size()));
}

#undef DEFAULT_CASE_MAKER_TEMPLATE
#undef DEFAULT_CASE_MAKER

#endif
