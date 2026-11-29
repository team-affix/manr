#include "composition/prog_fit_rules_manifest.hpp"

prog_fit_rules_manifest::prog_fit_rules_manifest(kernel_t& kernel, const std::vector<prog_sample>& samples)
    : poly_rules_(kernel)
    , pw_symbols_{.piecewise = kernel.symbols_.intern_symbol("pw"),
                  .branch = kernel.symbols_.intern_symbol("case"),
                  .region = kernel.symbols_.intern_symbol("when")}
    , abs_symbols_{.lambda = kernel.symbols_.intern_symbol("lam"),
                   .lambdas = kernel.symbols_.intern_symbol("lams"),
                   .application = kernel.symbols_.intern_symbol("app"),
                   .binding = kernel.symbols_.intern_symbol("let")}
    , prog_symbols_(intern_symbols(kernel))
    , index_table_()
    , index_maker_(kernel.symbols_, kernel.exprs_, index_table_, index_table_, index_table_, k_abs_default_indices)
    , list_symbols_{.nil = prog_symbols_.nil,
                    .cons = prog_symbols_.cons,
                    .append = prog_symbols_.append,
                    .reverse = prog_symbols_.reverse,
                    .map = prog_symbols_.map,
                    .filter = prog_symbols_.filter,
                    .fold = prog_symbols_.fold,
                    .lambda = prog_symbols_.lambda,
                    .input = index_table_.get_symbol(0),
                    .element = index_table_.get_symbol(0),
                    .head = index_table_.get_symbol(0),
                    .accumulator = index_table_.get_symbol(1)}
    , element_finder_(list_symbols_)
    , list_maker_(kernel.exprs_, list_symbols_)
    , lambda_maker_(kernel.literal_maker_, kernel.exprs_, prog_symbols_)
    , interpreter_(index_table_, kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, element_finder_,
                   list_maker_, kernel.hole_finder_, prog_symbols_)
    , evaluator_(interpreter_, prog_symbols_.point)
    , condition_evaluator_(interpreter_, kernel.literal_table_, prog_symbols_.point)
    , pw_evaluator_(evaluator_, condition_evaluator_, pw_symbols_)
    , function_maker_(kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , parser_(kernel.literal_maker_, kernel.exprs_, kernel.symbols_, kernel.exprs_, list_maker_)
    , matcher_(kernel.literal_table_, element_finder_)
    , binder_counter_(kernel.literal_table_, abs_symbols_)
    , bound_counter_(binder_counter_, abs_symbols_)
    , shifter_(index_table_, index_maker_, bound_counter_, kernel.exprs_)
    , substituter_(index_table_, shifter_, bound_counter_, kernel.exprs_)
    , reducer_(substituter_, shifter_, binder_counter_, kernel.literal_maker_, kernel.exprs_, abs_symbols_)
    , spec_builder_(kernel.hole_finder_, prog_symbols_.point)
    , enumerator_(interpreter_, matcher_, kernel.literal_table_, kernel.literal_maker_, index_maker_, kernel.exprs_,
                  element_finder_, lambda_maker_, kernel.cost_measurer_, prog_symbols_)
    , program_finder_(enumerator_)
    , hole_filler_(enumerator_)
    , points_(parse_samples(parser_, samples))
    , constants_(kernel.cost_measurer_)
    , programs_(spec_builder_, program_finder_)
    , compositions_(program_finder_, hole_filler_, interpreter_, matcher_, kernel.literal_table_, kernel.literal_maker_,
                    index_maker_, kernel.exprs_, kernel.exprs_, element_finder_, list_maker_, lambda_maker_,
                    kernel.cost_measurer_, spec_builder_, prog_symbols_)
    , hypotheses_(constants_, compositions_)
    , piecewise_(hypotheses_, pw_evaluator_, function_maker_, kernel.literal_table_, kernel.literal_maker_,
                 kernel.exprs_, pw_symbols_, prog_symbols_.point, kernel.poly_symbols_.add, kernel.poly_symbols_.sub,
                 kernel.poly_symbols_.mul, kernel.poly_symbols_.pow)
    , helpers_(shifter_, index_table_, index_maker_, bound_counter_, kernel.exprs_, kernel.exprs_,
               kernel.cost_measurer_, abs_symbols_)
    , local_rules_(piecewise_.binder_, piecewise_.absorber_, poly_rules_.local_rules_, helpers_)
    , root_rules_()
    , subterms_(local_rules_, kernel.exprs_)
    , rules_(subterms_, root_rules_)
    , initial_(piecewise_.builder_.build(points_, 0)) {}

prog_symbols prog_fit_rules_manifest::intern_symbols(kernel_t& kernel) {
    symbol_table& s = kernel.symbols_;
    return prog_symbols{.add = kernel.poly_symbols_.add,
                        .sub = kernel.poly_symbols_.sub,
                        .mul = kernel.poly_symbols_.mul,
                        .pow = kernel.poly_symbols_.pow,
                        .mod = s.intern_symbol("mod"),
                        .max = s.intern_symbol("max"),
                        .min = s.intern_symbol("min"),
                        .less = s.intern_symbol("lt"),
                        .less_equal = s.intern_symbol("le"),
                        .equal = s.intern_symbol("eq"),
                        .conjunction = s.intern_symbol("and"),
                        .disjunction = s.intern_symbol("or"),
                        .negation = s.intern_symbol("not"),
                        .piecewise = s.intern_symbol("pw"),
                        .region = s.intern_symbol("when"),
                        .nil = s.intern_symbol("nil"),
                        .cons = s.intern_symbol("cons"),
                        .head = s.intern_symbol("head"),
                        .tail = s.intern_symbol("tail"),
                        .length = s.intern_symbol("length"),
                        .reverse = s.intern_symbol("reverse"),
                        .append = s.intern_symbol("append"),
                        .sort = s.intern_symbol("sort"),
                        .unique = s.intern_symbol("unique"),
                        .member = s.intern_symbol("elem"),
                        .map = s.intern_symbol("map"),
                        .filter = s.intern_symbol("filter"),
                        .fold = s.intern_symbol("fold"),
                        .scan = s.intern_symbol("scan"),
                        .zip_with = s.intern_symbol("zipwith"),
                        .leaf = s.intern_symbol("leaf"),
                        .node = s.intern_symbol("node"),
                        .tree_fold = s.intern_symbol("tfold"),
                        .field = s.intern_symbol("field"),
                        .reachable = s.intern_symbol("reachable"),
                        .lambda = s.intern_symbol("lam"),
                        .lambdas = s.intern_symbol("lams"),
                        .application = s.intern_symbol("app"),
                        .binding = s.intern_symbol("let"),
                        .point = s.intern_symbol("point")};
}

std::vector<pw_data_point> prog_fit_rules_manifest::parse_samples(parser_t& parser,
                                                                  const std::vector<prog_sample>& samples) {
    std::vector<pw_data_point> points;
    points.reserve(samples.size());
    for (const prog_sample& sample : samples)
        points.push_back(pw_data_point{.input = parser.parse(sample.input), .output = parser.parse(sample.output)});
    return points;
}
