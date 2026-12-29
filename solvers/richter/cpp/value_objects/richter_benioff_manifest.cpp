#include "value_objects/richter_benioff_manifest.hpp"

richter_benioff_manifest::richter_benioff_manifest(const richter_benioff_settings& settings, const std::vector<sample>& samples)
    : dag_(settings.dag)
    , majority_definition_(dag_.primitive_maker_.make_primitive("maj", 3, boolean_majority_callable()))
    , triple_xor_definition_(dag_.primitive_maker_.make_primitive("xor3", 3, boolean_triple_xor_callable()))
    , choice_definition_(dag_.primitive_maker_.make_primitive("mux", 3, boolean_choice_callable()))
    , primitives_{dag_.and_definition_, dag_.or_definition_, dag_.xor_definition_, dag_.not_definition_,
                  dag_.true_definition_, dag_.false_definition_, majority_definition_, triple_xor_definition_,
                  choice_definition_}
    , odds_chooser_(dag_.weighted_chooser_)
    , root_chooser_(dag_.syntax_store_, dag_.syntax_store_, dag_.syntax_store_, dag_.node_walker_, odds_chooser_,
                    settings.dag.richter.cut_max_root_weight)
    , cut_grower_(dag_.syntax_store_, odds_chooser_, settings.dag.richter.cut_whole_subtree_permille,
                  settings.dag.richter.cut_stop_permille, settings.dag.richter.cut_child_mean_permille,
                  settings.dag.richter.cut_max_depth)
    , place_store_()
    , cut_maker_(place_store_, cut_grower_)
    , rewrite_lister_(dag_.law_rewriter_, dag_.law_maker_.make_laws())
    , candidate_chooser_(dag_.gain_finder_, dag_.annealing_store_, dag_.weighted_chooser_)
    , bdd_eraser_()
    , enumerating_eraser_()
    , helper_eraser_()
    , synthesizer_registry_({bdd_eraser_.erase_synthesizer(dag_.bdd_synthesizer_),
                             enumerating_eraser_.erase_synthesizer(dag_.enumerating_synthesizer_),
                             helper_eraser_.erase_synthesizer(dag_.helper_synthesizer_)})
    , candidate_collector_(synthesizer_registry_)
    , helper_registry_({helper_eraser_.erase_synthesizer(dag_.helper_synthesizer_)})
    , helper_collector_(helper_registry_)
    , helper_synthesis_perturber_(cut_maker_, dag_.cut_reader_, dag_.cut_row_deduplicator_, helper_collector_,
                                  candidate_chooser_, dag_.candidate_writer_, dag_.node_cooler_)
    , partner_cut_maker_(dag_.syntax_store_, dag_.syntax_store_, dag_.weighted_chooser_, cut_grower_)
    , cut_overlap_detector_()
    , helper_sharer_(dag_.cut_copier_, dag_.name_maker_, dag_.wired_call_maker_, dag_.candidate_fitter_,
                     dag_.candidate_writer_, dag_.cut_reader_)
    , helper_creator_(cut_maker_, partner_cut_maker_, dag_.cut_reader_, cut_overlap_detector_, helper_sharer_,
                      settings.partner_samples)
    , column_joiner_()
    , column_grouper_()
    , informative_wire_weigher_()
    , sufficiency_tester_(dag_.bit_reader_)
    , wire_proposer_(odds_chooser_, column_joiner_, column_grouper_, informative_wire_weigher_,
                     sufficiency_tester_)
    , wire_proposer_eraser_()
    , wire_proposer_registry_({wire_proposer_eraser_.erase_proposer(wire_proposer_)})
    , wire_proposal_collector_(wire_proposer_registry_)
    , wire_chooser_(dag_.weighted_chooser_, settings.wire_temperature)
    , wire_candidate_finder_(dag_.syntax_store_)
    , cut_rewirer_()
    , rewiring_store_()
    , synthesis_perturber_(cut_maker_, dag_.cut_reader_, wire_candidate_finder_, wire_proposal_collector_,
                           wire_chooser_, cut_rewirer_, dag_.cut_row_deduplicator_, candidate_collector_,
                           candidate_chooser_, dag_.candidate_writer_, dag_.node_cooler_, rewiring_store_,
                           rewiring_store_)
    , helper_call_finder_()
    , move_lister_(rewrite_lister_, helper_call_finder_, dag_.evaluation_lister_, dag_.evaluation_picker_,
                   dag_.merge_lister_, dag_.syntax_store_)
    , kind_chooser_(dag_.annealing_store_, odds_chooser_, settings.dag.richter.law_permille,
                    settings.dag.richter.helper_permille, settings.dag.merge_permille, k_core_default_reuse_permille)
    , move_maker_(dag_.candidate_writer_, dag_.call_inliner_, dag_.node_merger_, helper_synthesis_perturber_,
                  helper_creator_, synthesis_perturber_, odds_chooser_)
    , model_perturber_(root_chooser_, place_store_, move_lister_, kind_chooser_, move_maker_)
    , vocabulary_refresher_(dag_.syntax_store_, dag_.vocabulary_store_, primitives_)
    , model_copier_(dag_.definition_maker_)
    , best_model_()
    , best_model_recorder_(dag_.syntax_store_, dag_.best_model_store_, dag_.best_model_store_, dag_.model_printer_,
                           model_copier_, best_model_)
    , checkpoint_store_()
    , checkpoint_keeper_(dag_.syntax_store_, checkpoint_store_, checkpoint_store_, model_copier_, checkpoint_store_,
                         checkpoint_store_, settings.checkpoint_capacity)
    , checkpoint_restorer_(dag_.syntax_store_, dag_.column_store_, dag_.cut_index_, model_copier_,
                           dag_.model_tracer_, dag_.model_indexer_, samples, settings.dag.richter.budget)
    , backtracking_runner_(checkpoint_keeper_, dag_.syntax_store_, checkpoint_store_, checkpoint_store_,
                           odds_chooser_, checkpoint_restorer_, vocabulary_refresher_, model_perturber_,
                           best_model_recorder_, settings.checkpoint_interval, settings.backtrack_tolerance) {}
