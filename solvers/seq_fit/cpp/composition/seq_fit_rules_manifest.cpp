#include "composition/seq_fit_rules_manifest.hpp"

seq_fit_rules_manifest::seq_fit_rules_manifest(
    kernel_t& kernel,
    const std::vector<poly_sample>& samples,
    const poly_fit_limits& fit_limits)
    : poly_rules_(kernel)
    , pw_symbols_{.piecewise = kernel.symbols_.intern_symbol("pw"),
                  .branch = kernel.symbols_.intern_symbol("case"),
                  .region = kernel.symbols_.intern_symbol("when")}
    , abs_symbols_{.lambda = kernel.symbols_.intern_symbol("lam"),
                   .lambdas = kernel.symbols_.intern_symbol("lams"),
                   .application = kernel.symbols_.intern_symbol("app"),
                   .binding = kernel.symbols_.intern_symbol("let")}
    , seq_symbols_{.recurrence = kernel.symbols_.intern_symbol("rec"),
                   .power = kernel.symbols_.intern_symbol("exp"),
                   .tabulation = kernel.symbols_.intern_symbol("tabulate"),
                   .unfolding = kernel.symbols_.intern_symbol("unfold"),
                   .lambda = kernel.symbols_.intern_symbol("lam"),
                   .index = kernel.symbols_.intern_symbol("#0"),
                   .previous = {kernel.symbols_.intern_symbol("#1"), kernel.symbols_.intern_symbol("#2"),
                                kernel.symbols_.intern_symbol("#3")}}
    , num_symbols_{.prime = kernel.symbols_.intern_symbol("prime"),
                   .is_prime = kernel.symbols_.intern_symbol("is_prime")}
    , point_symbol_(kernel.symbols_.intern_symbol("point"))
    , less_symbol_(kernel.symbols_.intern_symbol("lt"))
    , fit_(kernel, {seq_symbols_.index}, fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , first_steps_(kernel, {seq_symbols_.index, seq_symbols_.previous[0]},
                   fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , second_steps_(kernel, {seq_symbols_.index, seq_symbols_.previous[0], seq_symbols_.previous[1]},
                    fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , third_steps_(kernel,
                   {seq_symbols_.index, seq_symbols_.previous[0], seq_symbols_.previous[1], seq_symbols_.previous[2]},
                   fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , first_free_steps_(kernel, {seq_symbols_.previous[0]}, fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , second_free_steps_(kernel, {seq_symbols_.previous[0], seq_symbols_.previous[1]},
                         fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , third_free_steps_(kernel, {seq_symbols_.previous[0], seq_symbols_.previous[1], seq_symbols_.previous[2]},
                        fit_limits, pw_symbols_, point_symbol_, less_symbol_)
    , prime_store_(k_num_default_max_value)
    , sieve_extender_(prime_store_)
    , nth_prime_finder_(prime_store_, prime_store_, prime_store_, sieve_extender_, prime_store_)
    , primality_finder_(prime_store_, prime_store_, sieve_extender_, prime_store_)
    , binder_counter_(kernel.literal_table_, abs_symbols_)
    , body_finder_(binder_counter_)
    , function_maker_(kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , evaluator_(fit_.evaluator_, third_steps_.evaluator_, body_finder_, kernel.literal_table_, kernel.literal_maker_,
                 kernel.exprs_, seq_symbols_, kernel.poly_symbols_, point_symbol_, k_seq_default_max_index)
    , conditions_(evaluator_, kernel.literal_table_, less_symbol_, fit_.equal_symbol_, fit_.modulo_symbol_)
    , body_evaluator_(evaluator_, conditions_, pw_symbols_)
    , numbers_(body_evaluator_, kernel.literal_table_, kernel.literal_maker_, nth_prime_finder_, primality_finder_,
               num_symbols_)
    , applying_(binder_counter_, numbers_)
    , pw_evaluator_(applying_, conditions_, pw_symbols_)
    , linear_solver_()
    , first_order_(kernel.literal_table_, first_steps_.converter_, first_steps_.interpolations_,
                   first_free_steps_.converter_, first_free_steps_.interpolations_, kernel.literal_maker_,
                   kernel.exprs_, first_steps_.evaluator_, seq_symbols_, fit_.variables_[0], point_symbol_, 1)
    , second_order_(kernel.literal_table_, second_steps_.converter_, second_steps_.interpolations_,
                    second_free_steps_.converter_, second_free_steps_.interpolations_, kernel.literal_maker_,
                    kernel.exprs_, second_steps_.evaluator_, seq_symbols_, fit_.variables_[0], point_symbol_, 2)
    , third_order_(kernel.literal_table_, third_steps_.converter_, third_steps_.interpolations_,
                   third_free_steps_.converter_, third_free_steps_.interpolations_, kernel.literal_maker_,
                   kernel.exprs_, third_steps_.evaluator_, seq_symbols_, fit_.variables_[0], point_symbol_, 3)
    , primes_(kernel.literal_table_, nth_prime_finder_, primality_finder_, kernel.exprs_, num_symbols_, seq_symbols_.index)
    , hypotheses_(fit_.hypotheses_, first_order_, second_order_, third_order_, primes_)
    , piecewise_(hypotheses_, pw_evaluator_, function_maker_, kernel.literal_table_, kernel.literal_maker_,
                 kernel.exprs_, kernel.exprs_, pw_symbols_, point_symbol_, kernel.poly_symbols_.add,
                 kernel.poly_symbols_.sub, kernel.poly_symbols_.mul, kernel.poly_symbols_.pow)
    , closer_(body_finder_, kernel.polynomial_finder_, kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, seq_symbols_,
              kernel.poly_symbols_)
    , linear_closer_(body_finder_, kernel.polynomial_finder_, kernel.literal_table_, kernel.literal_maker_, kernel.exprs_,
                     linear_solver_, kernel.cost_measurer_, seq_symbols_, kernel.poly_symbols_)
    , unfolder_(body_finder_, kernel.exprs_, seq_symbols_)
    , merger_(binder_counter_, kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , open_lists_(kernel.literal_table_, kernel.hole_finder_, kernel.literal_maker_, kernel.exprs_,
                  kernel.symbols_.intern_symbol("cons"), point_symbol_, seq_symbols_.tabulation, pw_symbols_)
    , power_merger_(kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, kernel.cost_measurer_, seq_symbols_,
                    kernel.poly_symbols_)
    , atoms_(kernel.polynomial_finder_, kernel.subtractor_, kernel.quotient_finder_, kernel.renderer_, kernel.exprs_,
             kernel.exprs_, kernel.cost_measurer_, kernel.hole_finder_, kernel.poly_symbols_,
             poly_rules_.hole_symbols_, kernel.numbered_interner_.intern_numbered("%term", k_atom_symbols))
    , atom_scopes_(atoms_, kernel.exprs_)
    , local_rules_(piecewise_.binder_, piecewise_.absorber_, closer_, linear_closer_, unfolder_, merger_,
                   poly_rules_.local_rules_, power_merger_)
    , root_rules_(open_lists_, atom_scopes_)
    , subterms_(local_rules_, kernel.exprs_)
    , rules_(subterms_, root_rules_)
    , initial_(piecewise_.builder_.build(fit_.converter_.convert(samples), 0)) {}
