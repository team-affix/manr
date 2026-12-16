#include "value_objects/richter_manifest.hpp"


richter_manifest::richter_manifest(const richter_settings& settings)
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
    , random_source_(settings.seed)
    , trace_()
    , step_counter_()
    , slack_finder_(trace_, trace_, step_counter_)
    , sample_transposer_()
    , example_transposer_()
    , column_transposer_()
    , column_fitter_()
    , sample_fitter_()
    , model_tracer_(sample_transposer_, sample_fitter_, trace_, trace_)
    , region_finder_()
    , signature_finder_()
    , evaluation_finder_()
    , row_reader_(step_counter_)
    , cut_reader_(region_finder_, signature_finder_, trace_, evaluation_finder_, row_reader_)
    , cycle_detector_()
    , candidate_fitter_(cycle_detector_, slack_finder_, column_fitter_, evaluation_finder_, row_reader_)
    , reach_store_()
    , node_replacer_(reach_store_, reach_store_, reach_store_)
    , neighbourhood_warmer_(reach_store_, reach_store_, reach_store_)
    , node_cooler_(reach_store_, reach_store_)
    , node_indexer_(reach_store_, reach_store_, reach_store_, reach_store_, reach_store_)
    , node_unindexer_(reach_store_, reach_store_, reach_store_, reach_store_, reach_store_)
    , model_indexer_(reach_store_, node_indexer_)
    , syntax_replacer_(id_maker_, node_replacer_, node_indexer_, node_unindexer_, neighbourhood_warmer_)
    , record_replacer_()
    , cut_replacer_(syntax_replacer_, record_replacer_, step_counter_, trace_, trace_)
    , syntax_inliner_(id_maker_, node_replacer_, node_indexer_, node_unindexer_, neighbourhood_warmer_)
    , record_inliner_()
    , call_inliner_(syntax_inliner_, trace_, evaluation_finder_, record_inliner_, step_counter_, trace_, trace_)
    , expression_finder_()
    , size_counter_(expression_finder_)
    , term_writer_(id_maker_)
    , subtree_reader_()
    , term_reader_(subtree_reader_)
    , vocabulary_store_()
    , random_term_maker_(vocabulary_store_, random_source_, settings.random_term_children_permille)
    , bdd_synthesizer_(term_writer_, definition_maker_, name_maker_, and_definition_, or_definition_, not_definition_,
                       true_definition_, false_definition_)
    , dnf_synthesizer_(term_writer_, definition_maker_, name_maker_, and_definition_, or_definition_, not_definition_,
                       true_definition_, false_definition_)
    , enumerating_synthesizer_(vocabulary_store_, term_writer_, definition_maker_, name_maker_,
                               settings.max_enumerated, settings.max_enumerated_size, settings.max_fits)
    , helper_synthesizer_(example_transposer_, vocabulary_store_, term_writer_, definition_maker_, name_maker_,
                          settings.max_wirings)
    , random_synthesizer_(example_transposer_, random_term_maker_, term_writer_, definition_maker_, name_maker_,
                          settings.random_terms)
    , bdd_eraser_()
    , dnf_eraser_()
    , enumerating_eraser_()
    , helper_eraser_()
    , random_eraser_()
    , synthesizer_registry_({bdd_eraser_.erase_synthesizer(bdd_synthesizer_),
                             dnf_eraser_.erase_synthesizer(dnf_synthesizer_),
                             enumerating_eraser_.erase_synthesizer(enumerating_synthesizer_),
                             helper_eraser_.erase_synthesizer(helper_synthesizer_),
                             random_eraser_.erase_synthesizer(random_synthesizer_)})
    , candidate_collector_(synthesizer_registry_)
    , example_deduplicator_()
    , model_synthesizer_(example_deduplicator_, candidate_collector_, example_transposer_, column_fitter_,
                         size_counter_, term_reader_, term_writer_, definition_maker_)
    , candidate_writer_(candidate_fitter_, cut_replacer_, call_inliner_)
    , gain_finder_(reach_store_)
    , annealing_store_(settings.temperature, settings.growing_law_permille)
    , candidate_chooser_(gain_finder_, annealing_store_, random_source_)
    , random_cut_maker_(reach_store_, reach_store_, reach_store_, random_source_, settings.cut_max_root_weight,
                        settings.cut_whole_subtree_permille, settings.cut_stop_permille,
                        settings.cut_child_mean_permille, settings.cut_max_depth)
    , flat_heat_store_()
    , uniform_cut_maker_(reach_store_, reach_store_, flat_heat_store_, random_source_, settings.cut_max_root_weight,
                         settings.cut_whole_subtree_permille, settings.cut_stop_permille,
                         settings.cut_child_mean_permille, settings.cut_max_depth)
    , synthesis_perturber_(random_cut_maker_, cut_reader_, column_transposer_, example_deduplicator_,
                           candidate_collector_, candidate_chooser_, candidate_writer_, node_cooler_)
    , record_extractor_(record_replacer_)
    , cut_copier_(id_maker_, definition_maker_)
    , syntax_extractor_(cut_copier_, syntax_replacer_)
    , cut_extractor_(region_finder_, signature_finder_, trace_, evaluation_finder_, row_reader_, slack_finder_,
                     syntax_extractor_, record_extractor_, trace_, trace_)
    , cut_index_()
    , cut_indexer_(cut_index_, cut_index_, random_source_)
    , partner_finder_(cut_index_, cut_index_, reach_store_, region_finder_, signature_finder_, cut_copier_,
                      name_maker_)
    , wired_call_maker_(term_writer_, definition_maker_, name_maker_)
    , helper_creator_(uniform_cut_maker_, cut_reader_, partner_finder_, cut_indexer_, cut_extractor_,
                      wired_call_maker_, candidate_writer_, name_maker_)
    , helper_reuser_(reach_store_, uniform_cut_maker_, cut_reader_, column_transposer_, example_deduplicator_,
                     helper_synthesizer_, gain_finder_, candidate_writer_)
    , helper_perturber_(helper_reuser_, helper_creator_, random_source_)
    , inlining_perturber_(reach_store_, reach_store_, call_inliner_, random_source_)
    , law_matcher_(subtree_reader_)
    , law_applier_(reach_store_, reach_store_, law_matcher_, cut_reader_, term_writer_, definition_maker_, name_maker_,
                   gain_finder_, candidate_writer_, random_source_)
    , law_maker_(and_definition_, or_definition_, xor_definition_, not_definition_, true_definition_, false_definition_)
    , law_perturber_(law_applier_, inlining_perturber_, annealing_store_, random_source_, law_maker_.make_laws())
    , model_printer_()
    , best_model_store_()
    , model_searcher_(model_indexer_, vocabulary_store_, reach_store_, synthesis_perturber_, law_perturber_,
                      helper_perturber_, reach_store_, model_printer_, best_model_store_, best_model_store_,
                      random_source_, primitives_, settings.law_permille, settings.helper_permille)
    , accuracy_measurer_(sample_transposer_) {}
