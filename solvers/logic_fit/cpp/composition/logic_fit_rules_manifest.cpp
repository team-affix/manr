#include "composition/logic_fit_rules_manifest.hpp"

logic_fit_rules_manifest::logic_fit_rules_manifest(
    kernel_t& kernel, size_t arity, const std::vector<poly_sample>& samples)
    : pw_symbols_{.piecewise = kernel.symbols_.intern_symbol("pw"),
                  .branch = kernel.symbols_.intern_symbol("case"),
                  .region = kernel.symbols_.intern_symbol("when")}
    , abs_symbols_{.lambda = kernel.symbols_.intern_symbol("lam"),
                   .lambdas = kernel.symbols_.intern_symbol("lams"),
                   .application = kernel.symbols_.intern_symbol("app"),
                   .binding = kernel.symbols_.intern_symbol("let")}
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
    , fit_(kernel, logic_symbols_, kernel.input_interner_.intern_inputs(arity), point_symbol_,
           k_logic_default_max_decompositions)
    , converter_(kernel.literal_maker_, kernel.exprs_, point_symbol_)
    , evaluator_(fit_.conditions_, kernel.literal_maker_)
    , binder_counter_(kernel.literal_table_, abs_symbols_)
    , applying_(binder_counter_, evaluator_)
    , pw_evaluator_(applying_, fit_.conditions_, pw_symbols_)
    , function_maker_(kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , hole_collector_()
    , constants_(kernel.cost_measurer_)
    , inner_(fit_.parities_, fit_.primitives_)
    , decompositions_(fit_.table_finder_, inner_, kernel.literal_maker_, fit_.point_maker_, kernel.exprs_,
                      logic_symbols_, fit_.variables_)
    , hypotheses_(constants_, fit_.parities_, fit_.covers_, fit_.primitives_, decompositions_, fit_.compositions_)
    , piecewise_(hypotheses_, pw_evaluator_, function_maker_, kernel.literal_table_, kernel.literal_maker_,
                 kernel.exprs_, kernel.exprs_, pw_symbols_, point_symbol_, kernel.poly_symbols_.add,
                 kernel.poly_symbols_.sub, kernel.poly_symbols_.mul, kernel.poly_symbols_.pow)
    , simplifier_(kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, logic_symbols_)
    , refitter_(kernel.cost_measurer_, fit_.conditions_, fit_.hypotheses_, kernel.literal_table_, hole_collector_,
                kernel.literal_maker_, fit_.point_maker_, kernel.exprs_, logic_symbols_, fit_.variables_)
    , local_rules_(piecewise_.binder_, piecewise_.absorber_, simplifier_, refitter_)
    , root_rules_()
    , subterms_(local_rules_, kernel.exprs_)
    , rules_(subterms_, root_rules_)
    , initial_(piecewise_.builder_.build(converter_.convert(samples), 0)) {}
