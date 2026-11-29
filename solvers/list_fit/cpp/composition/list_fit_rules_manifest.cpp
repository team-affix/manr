#include "composition/list_fit_rules_manifest.hpp"

list_fit_rules_manifest::list_fit_rules_manifest(
    kernel_t& kernel, const std::vector<list_sample>& samples, const poly_fit_limits& fit_limits)
    : poly_rules_(kernel)
    , pw_symbols_{.piecewise = kernel.symbols_.intern_symbol("pw"),
                  .branch = kernel.symbols_.intern_symbol("case"),
                  .region = kernel.symbols_.intern_symbol("when")}
    , abs_symbols_{.lambda = kernel.symbols_.intern_symbol("lam"),
                   .lambdas = kernel.symbols_.intern_symbol("lams"),
                   .application = kernel.symbols_.intern_symbol("app"),
                   .binding = kernel.symbols_.intern_symbol("let")}
    , list_symbols_{.nil = kernel.symbols_.intern_symbol("nil"),
                    .cons = kernel.symbols_.intern_symbol("cons"),
                    .append = kernel.symbols_.intern_symbol("append"),
                    .reverse = kernel.symbols_.intern_symbol("reverse"),
                    .map = kernel.symbols_.intern_symbol("map"),
                    .filter = kernel.symbols_.intern_symbol("filter"),
                    .fold = kernel.symbols_.intern_symbol("fold"),
                    .lambda = kernel.symbols_.intern_symbol("lam"),
                    .input = kernel.symbols_.intern_symbol("#0"),
                    .element = kernel.symbols_.intern_symbol("#0"),
                    .head = kernel.symbols_.intern_symbol("#0"),
                    .accumulator = kernel.symbols_.intern_symbol("#1")}
    , num_symbols_{.prime = kernel.symbols_.intern_symbol("prime"),
                   .is_prime = kernel.symbols_.intern_symbol("is_prime")}
    , logic_symbols_{.conjunction = kernel.symbols_.intern_symbol("and"),
                     .disjunction = kernel.symbols_.intern_symbol("or"),
                     .exclusion = kernel.symbols_.intern_symbol("xor"),
                     .negation = kernel.symbols_.intern_symbol("not"),
                     .equivalence = kernel.symbols_.intern_symbol("xnor"),
                     .alternative_denial = kernel.symbols_.intern_symbol("nand"),
                     .joint_denial = kernel.symbols_.intern_symbol("nor"),
                     .implication = kernel.symbols_.intern_symbol("imp"),
                     .majority = kernel.symbols_.intern_symbol("maj"),
                     .multiplexer = kernel.symbols_.intern_symbol("mux")}
    , point_symbol_(kernel.symbols_.intern_symbol("point"))
    , less_symbol_(kernel.symbols_.intern_symbol("lt"))
    , element_fit_(kernel, {"#0"}, fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , step_fit_(kernel, {"#0", "#1"}, fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , element_finder_(list_symbols_)
    , list_maker_(kernel.exprs_, list_symbols_)
    , binder_counter_(kernel.literal_table_, abs_symbols_)
    , body_finder_(binder_counter_)
    , function_maker_(kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , prime_store_(k_num_default_max_value)
    , sieve_extender_(prime_store_)
    , nth_prime_finder_(prime_store_, prime_store_, prime_store_, sieve_extender_, prime_store_)
    , primality_finder_(prime_store_, prime_store_, sieve_extender_, prime_store_)
    , connective_evaluator_(logic_symbols_)
    , numbers_(element_fit_.pw_evaluator_, kernel.literal_table_, kernel.literal_maker_, nth_prime_finder_,
               primality_finder_, num_symbols_)
    , number_conditions_(element_fit_.conditions_, numbers_, kernel.literal_table_, primality_finder_, num_symbols_)
    , conditions_(number_conditions_, connective_evaluator_, logic_symbols_)
    , element_values_(numbers_, conditions_, pw_symbols_)
    , step_numbers_(step_fit_.pw_evaluator_, kernel.literal_table_, kernel.literal_maker_, nth_prime_finder_,
                    primality_finder_, num_symbols_)
    , step_number_conditions_(step_fit_.conditions_, step_numbers_, kernel.literal_table_, primality_finder_,
                              num_symbols_)
    , step_conditions_(step_number_conditions_, connective_evaluator_, logic_symbols_)
    , step_values_(step_numbers_, step_conditions_, pw_symbols_)
    , evaluator_(element_finder_, list_maker_, kernel.exprs_, kernel.literal_table_, element_values_, conditions_,
                 step_values_, body_finder_, binder_counter_, list_symbols_, point_symbol_)
    , list_conditions_(evaluator_, kernel.literal_table_, less_symbol_)
    , applying_(binder_counter_, evaluator_)
    , plain_evaluator_(applying_, list_conditions_, pw_symbols_)
    , pw_evaluator_(reducer_, plain_evaluator_)
    , converter_(list_maker_, kernel.literal_maker_)
    , constants_(kernel.cost_measurer_)
    , primes_(kernel.literal_table_, nth_prime_finder_, primality_finder_, kernel.exprs_, num_symbols_, list_symbols_.element)
    , atoms_(kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, list_symbols_.element, less_symbol_,
             element_fit_.equal_symbol_, element_fit_.modulo_symbol_, num_symbols_.is_prime)
    , condition_logic_(kernel, logic_symbols_, intern_placeholders(kernel), point_symbol_)
    , combinations_(atoms_, conditions_, connective_evaluator_, condition_logic_.hypotheses_, kernel.cost_measurer_,
                    kernel.literal_table_, kernel.literal_maker_, condition_logic_.point_maker_, kernel.exprs_,
                    logic_symbols_, condition_logic_.variables_)
    , conditions_union_(primes_, combinations_)
    , assembler_(kernel.exprs_, pw_symbols_)
    , guarded_(conditions_union_, atoms_, element_fit_.hypotheses_, element_fit_.interpolations_, element_values_,
               kernel.cost_measurer_, kernel.literal_maker_, kernel.exprs_, assembler_, pw_symbols_)
    , integer_maps_(element_finder_, kernel.literal_table_, element_fit_.converter_, guarded_, kernel.exprs_,
                    list_symbols_)
    , integer_folds_(kernel.literal_table_, step_fit_.converter_, step_fit_.hypotheses_, kernel.exprs_, list_symbols_)
    , filterings_(element_finder_, kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, conditions_union_,
                  list_symbols_, less_symbol_, point_symbol_)
    , maps_(element_finder_, element_fit_.hypotheses_, kernel.exprs_, list_symbols_, point_symbol_)
    , folds_(step_fit_.hypotheses_, kernel.exprs_, list_symbols_, point_symbol_)
    , affine_solver_()
    , affine_accumulator_()
    , affine_folds_(element_finder_, kernel.literal_table_, affine_solver_, affine_accumulator_, kernel.renderer_,
                    kernel.literal_maker_, kernel.exprs_, list_symbols_, fit_limits.max_degree,
                    k_list_default_max_multiplier, k_list_default_max_fold_starts)
    , extremum_folds_(element_finder_, kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, list_symbols_,
                      pw_symbols_, less_symbol_)
    , product_folds_(element_finder_, kernel.literal_table_, kernel.renderer_, kernel.literal_maker_, kernel.exprs_,
                     list_symbols_, k_list_default_max_factor_slope, k_list_default_max_factor_offset)
    , count_folds_(element_finder_, kernel.literal_table_, kernel.renderer_, kernel.literal_maker_, kernel.exprs_,
                   list_symbols_, pw_symbols_, less_symbol_)
    , map_filters_(element_finder_, kernel.literal_table_, element_fit_.converter_, element_fit_.hypotheses_,
                   conditions_union_, kernel.literal_maker_, kernel.exprs_, list_symbols_, less_symbol_, point_symbol_)
    , selection_folds_(element_finder_, kernel.literal_table_, element_fit_.converter_, element_fit_.hypotheses_,
                       kernel.literal_maker_, kernel.exprs_, list_symbols_, pw_symbols_, less_symbol_)
    , factor_solver_()
    , factor_evaluator_()
    , factor_folds_(element_finder_, kernel.literal_table_, factor_solver_, factor_evaluator_, element_fit_.converter_,
                    element_fit_.hypotheses_, kernel.literal_maker_, kernel.exprs_, list_symbols_,
                    kernel.poly_symbols_.mul)
    , sum_solver_()
    , sum_evaluator_()
    , sum_folds_(element_finder_, kernel.literal_table_, sum_solver_, sum_evaluator_, element_fit_.converter_, guarded_,
                 kernel.literal_maker_, kernel.exprs_, list_symbols_, pw_symbols_, kernel.poly_symbols_.add)
    , listed_folds_(element_finder_, kernel.exprs_, list_symbols_)
    , reversals_(element_finder_, kernel.exprs_, list_symbols_)
    , hypotheses_(constants_, integer_maps_, integer_folds_, filterings_, maps_, folds_, affine_folds_, extremum_folds_,
                  product_folds_, count_folds_, map_filters_, selection_folds_, factor_folds_, sum_folds_,
                  listed_folds_, reversals_)
    , piecewise_(hypotheses_, pw_evaluator_, function_maker_, kernel.literal_table_, kernel.literal_maker_,
                 kernel.exprs_, pw_symbols_, point_symbol_, kernel.poly_symbols_.add, kernel.poly_symbols_.sub,
                 kernel.poly_symbols_.mul, kernel.poly_symbols_.pow)
    , index_table_()
    , index_maker_(kernel.symbols_, kernel.exprs_, index_table_, index_table_, index_table_, k_abs_default_indices)
    , bound_counter_(binder_counter_, abs_symbols_)
    , shifter_(index_table_, index_maker_, bound_counter_, kernel.exprs_)
    , substituter_(index_table_, shifter_, bound_counter_, kernel.exprs_)
    , reducer_(substituter_, shifter_, binder_counter_, kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , map_fuser_(substituter_, kernel.cost_measurer_, kernel.exprs_, list_symbols_)
    , identity_maps_(list_symbols_)
    , filter_fuser_(kernel.exprs_, list_symbols_, logic_symbols_.conjunction)
    , reverse_canceller_(kernel.exprs_, list_symbols_)
    , holes_(poly_rules_.holes_, kernel.exprs_)
    , fold_laws_(kernel.exprs_, list_symbols_)
    , fold_map_fuser_(shifter_, substituter_, kernel.cost_measurer_, kernel.exprs_, list_symbols_)
    , nil_binder_(kernel.exprs_, list_symbols_)
    , nil_scopes_(nil_binder_, kernel.exprs_)
    , helpers_(shifter_, index_table_, index_maker_, bound_counter_, kernel.exprs_, kernel.exprs_,
               kernel.cost_measurer_, abs_symbols_)
    , local_rules_(piecewise_.binder_, piecewise_.absorber_, poly_rules_.local_rules_, map_fuser_, identity_maps_,
                   filter_fuser_, reverse_canceller_, fold_laws_, fold_map_fuser_, helpers_)
    , root_rules_(holes_, nil_scopes_)
    , subterms_(local_rules_, kernel.exprs_)
    , rules_(subterms_, root_rules_)
    , initial_(piecewise_.builder_.build(converter_.convert(samples), 0)) {}

// The placeholder inputs of a condition's truth table over its atoms, one per atom a condition may combine.
std::vector<uint32_t> list_fit_rules_manifest::intern_placeholders(kernel_t& kernel) {
    std::vector<uint32_t> ids;
    for (size_t index = 0; index < k_list_condition_atoms; ++index)
        ids.push_back(kernel.symbols_.intern_symbol("%atom" + std::to_string(index)));
    return ids;
}
