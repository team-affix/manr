#include "value_objects/richter_dag_manifest.hpp"

richter_dag_manifest::richter_dag_manifest(const richter_dag_settings& settings)
    : id_maker_()
    , name_maker_()
    , tracing_evaluator_()
    , definition_maker_(tracing_evaluator_)
    , primitive_maker_()
    , and_definition_(primitive_maker_.make_primitive("and", 2, boolean_and_callable()))
    , or_definition_(primitive_maker_.make_primitive("or", 2, boolean_or_callable()))
    , xor_definition_(primitive_maker_.make_primitive("xor", 2, boolean_xor_callable()))
    , not_definition_(primitive_maker_.make_primitive("not", 1, boolean_not_callable()))
    , true_definition_(primitive_maker_.make_primitive("true", 0, boolean_constant_callable(true)))
    , false_definition_(primitive_maker_.make_primitive("false", 0, boolean_constant_callable(false)))
    , primitives_{and_definition_, or_definition_, xor_definition_, not_definition_, true_definition_,
                  false_definition_}
    , random_source_(settings.richter.seed)
    , trace_()
    , step_counter_()
    , slack_finder_(trace_, trace_, step_counter_)
    , sample_transposer_()
    , example_transposer_()
    , column_transposer_()
    , column_fitter_()
    , sample_fitter_()
    , model_tracer_(sample_transposer_, sample_fitter_, trace_, trace_)
    , node_walker_()
    , region_finder_(node_walker_)
    , signature_finder_()
    , evaluation_finder_()
    , row_reader_(step_counter_)
    , cut_reader_(region_finder_, signature_finder_, trace_, evaluation_finder_, row_reader_)
    , cycle_detector_()
    , syntax_store_()
    , node_interner_(syntax_store_, id_maker_, syntax_store_, syntax_store_, syntax_store_)
    , node_freer_(syntax_store_, syntax_store_, syntax_store_, syntax_store_, syntax_store_)
    , usage_redirector_(syntax_store_, syntax_store_, syntax_store_, syntax_store_, syntax_store_, syntax_store_,
                        node_freer_)
    , body_interner_(node_interner_)
    , neighbourhood_warmer_(syntax_store_, syntax_store_)
    , node_cooler_(syntax_store_, syntax_store_)
    , model_indexer_(syntax_store_, syntax_store_, syntax_store_)
    , input_reader_()
    , write_planner_(input_reader_, syntax_store_, syntax_store_)
    , candidate_fitter_(cycle_detector_, write_planner_, slack_finder_, step_counter_, column_fitter_)
    , record_replacer_()
    , cut_replacer_(input_reader_, body_interner_, usage_redirector_, neighbourhood_warmer_, record_replacer_,
                    step_counter_, trace_, trace_)
    , candidate_writer_(candidate_fitter_, cut_replacer_)
    , expression_finder_()
    , size_counter_(expression_finder_)
    , term_writer_(id_maker_)
    , dag_term_writer_(id_maker_)
    , subtree_reader_()
    , term_reader_(subtree_reader_)
    , vocabulary_store_()
    , random_term_maker_(vocabulary_store_, random_source_, settings.richter.random_term_children_permille)
    , bdd_synthesizer_(term_writer_, definition_maker_, name_maker_, and_definition_, or_definition_, not_definition_,
                       true_definition_, false_definition_)
    , enumerating_synthesizer_(vocabulary_store_, term_writer_, definition_maker_, name_maker_,
                               settings.richter.max_enumerated, settings.richter.max_enumerated_size,
                               settings.richter.max_fits)
    , helper_synthesizer_(example_transposer_, vocabulary_store_, term_writer_, definition_maker_, name_maker_,
                          settings.richter.max_wirings)
    , random_synthesizer_(example_transposer_, random_term_maker_, term_writer_, definition_maker_, name_maker_,
                          settings.richter.random_terms)
    , bdd_eraser_()
    , enumerating_eraser_()
    , helper_eraser_()
    , random_eraser_()
    , synthesizer_registry_({bdd_eraser_.erase_synthesizer(bdd_synthesizer_),
                             enumerating_eraser_.erase_synthesizer(enumerating_synthesizer_),
                             helper_eraser_.erase_synthesizer(helper_synthesizer_),
                             random_eraser_.erase_synthesizer(random_synthesizer_)})
    , candidate_collector_(synthesizer_registry_)
    , example_deduplicator_()
    , model_synthesizer_(example_deduplicator_, candidate_collector_, example_transposer_, column_fitter_,
                         size_counter_, term_reader_, dag_term_writer_, definition_maker_)
    , annealing_store_(settings.richter.temperature, settings.richter.growing_law_permille)
    , candidate_chooser_(write_planner_, annealing_store_, random_source_)
    , random_cut_maker_(syntax_store_, syntax_store_, syntax_store_, syntax_store_, node_walker_, random_source_,
                        settings.richter.cut_max_root_weight, settings.richter.cut_whole_subtree_permille,
                        settings.richter.cut_stop_permille, settings.richter.cut_child_mean_permille,
                        settings.richter.cut_max_depth, settings.all_usages_permille)
    , synthesis_perturber_(random_cut_maker_, cut_reader_, column_transposer_, example_deduplicator_,
                           candidate_collector_, candidate_chooser_, candidate_writer_, node_cooler_)
    , model_printer_()
    , best_model_store_()
    , model_searcher_(model_indexer_, vocabulary_store_, syntax_store_, synthesis_perturber_, syntax_store_,
                      model_printer_, best_model_store_, best_model_store_, primitives_)
    , accuracy_measurer_(sample_transposer_) {}
