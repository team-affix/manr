#include "value_objects/richter_manifest.hpp"


richter_manifest::richter_manifest(uint64_t seed)
    : id_maker_()
    , name_maker_()
    , tracing_evaluator_()
    , definition_maker_(tracing_evaluator_)
    , primitive_maker_()
    , and_definition_(primitive_maker_.make_primitive("and", 2, boolean_and_callable()))
    , or_definition_(primitive_maker_.make_primitive("or", 2, boolean_or_callable()))
    , not_definition_(primitive_maker_.make_primitive("not", 1, boolean_not_callable()))
    , true_definition_(primitive_maker_.make_primitive("true", 0, boolean_constant_callable(true)))
    , false_definition_(primitive_maker_.make_primitive("false", 0, boolean_constant_callable(false)))
    , primitives_{and_definition_, or_definition_, not_definition_, true_definition_, false_definition_}
    , trace_()
    , step_counter_()
    , slack_finder_(trace_, step_counter_)
    , example_fitter_()
    , sample_fitter_()
    , model_tracer_(sample_fitter_, trace_, trace_)
    , region_finder_()
    , signature_finder_()
    , evaluation_finder_()
    , row_reader_(step_counter_)
    , cut_reader_(region_finder_, signature_finder_, trace_, evaluation_finder_, row_reader_)
    , cycle_detector_()
    , candidate_fitter_(cycle_detector_, slack_finder_, example_fitter_, evaluation_finder_, row_reader_)
    , node_replacer_()
    , syntax_replacer_(id_maker_, node_replacer_)
    , record_replacer_()
    , cut_replacer_(syntax_replacer_, record_replacer_)
    , syntax_inliner_(id_maker_, node_replacer_)
    , record_inliner_()
    , call_inliner_(syntax_inliner_, trace_, evaluation_finder_, record_inliner_)
    , expression_finder_()
    , size_counter_(expression_finder_)
    , cut_finder_(expression_finder_)
    , gain_finder_(expression_finder_)
    , term_writer_(id_maker_)
    , term_reader_()
    , vocabulary_store_()
    , dnf_synthesizer_(term_writer_, definition_maker_, name_maker_, and_definition_, or_definition_, not_definition_,
                       true_definition_, false_definition_)
    , enumerating_synthesizer_(vocabulary_store_, term_writer_, definition_maker_, name_maker_)
    , helper_synthesizer_(vocabulary_store_, term_writer_, definition_maker_, name_maker_)
    , dnf_eraser_()
    , enumerating_eraser_()
    , helper_eraser_()
    , synthesizer_registry_({dnf_eraser_.erase_synthesizer(dnf_synthesizer_),
                             enumerating_eraser_.erase_synthesizer(enumerating_synthesizer_),
                             helper_eraser_.erase_synthesizer(helper_synthesizer_)})
    , candidate_collector_(synthesizer_registry_)
    , example_deduplicator_()
    , rewrite_collector_()
    , exhaustive_stopper_()
    , random_source_(seed)
    , cut_sampler_(cut_finder_, random_source_)
    , step_finder_(cut_sampler_, cut_reader_, example_deduplicator_, candidate_collector_, rewrite_collector_,
                   gain_finder_, candidate_fitter_, exhaustive_stopper_)
    , reducer_(step_finder_, cut_replacer_, call_inliner_)
    , model_synthesizer_(example_deduplicator_, candidate_collector_, example_fitter_, size_counter_, term_reader_,
                         term_writer_, definition_maker_)
    , random_term_maker_(vocabulary_store_, random_source_)
    , move_acceptor_(random_source_)
    , candidate_writer_(gain_finder_, move_acceptor_, candidate_fitter_, cut_replacer_, call_inliner_)
    , term_perturber_(cut_finder_, cut_reader_, random_term_maker_, term_writer_, definition_maker_, candidate_writer_,
                      random_source_)
    , synthesis_perturber_(cut_finder_, cut_reader_, example_deduplicator_, candidate_collector_, candidate_writer_,
                           random_source_)
    , record_extractor_(record_replacer_)
    , syntax_extractor_(id_maker_, definition_maker_, syntax_replacer_)
    , cut_extractor_(region_finder_, signature_finder_, trace_, evaluation_finder_, row_reader_, slack_finder_,
                     syntax_extractor_, record_extractor_)
    , extraction_perturber_(cut_finder_, region_finder_, signature_finder_, move_acceptor_, cut_extractor_,
                            name_maker_, random_source_)
    , helper_finder_()
    , single_call_inliner_(helper_finder_, call_inliner_)
    , model_printer_()
    , best_model_store_()
    , model_searcher_(vocabulary_store_, helper_finder_, term_perturber_, synthesis_perturber_, extraction_perturber_,
                      reducer_,
                      single_call_inliner_, size_counter_, model_printer_, best_model_store_, best_model_store_,
                      random_source_, primitives_)
    , accuracy_measurer_() {}
