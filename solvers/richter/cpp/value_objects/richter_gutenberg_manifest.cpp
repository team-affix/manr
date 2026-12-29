#include "value_objects/richter_gutenberg_manifest.hpp"

richter_gutenberg_manifest::richter_gutenberg_manifest(const richter_gutenberg_settings& settings)
    : dag_(settings.dag)
    , wire_candidate_finder_(dag_.syntax_store_)
    , sufficiency_tester_(dag_.bit_reader_)
    , wire_trimmer_(dag_.random_source_, sufficiency_tester_)
    , keeping_wire_proposer_()
    , random_wire_proposer_(dag_.random_source_, sufficiency_tester_, wire_trimmer_, settings.max_drawn_wires)
    , extending_wire_proposer_(dag_.random_source_, wire_trimmer_, settings.added_wires)
    , keeping_eraser_()
    , random_eraser_()
    , extending_eraser_()
    , wire_proposer_registry_({keeping_eraser_.erase_proposer(keeping_wire_proposer_)})
    , wire_proposal_collector_(wire_proposer_registry_)
    , wire_chooser_(dag_.weighted_chooser_, settings.wire_temperature)
    , cut_rewirer_()
    , rewiring_store_()
    , wired_synthesis_perturber_(dag_.random_cut_maker_, dag_.cut_reader_, wire_candidate_finder_,
                                 wire_proposal_collector_, wire_chooser_, cut_rewirer_, dag_.cut_row_deduplicator_,
                                 dag_.candidate_collector_, dag_.candidate_chooser_, dag_.candidate_writer_,
                                 dag_.node_cooler_, rewiring_store_, rewiring_store_)
    , model_searcher_(dag_.model_indexer_, dag_.vocabulary_store_, dag_.syntax_store_, wired_synthesis_perturber_,
                      dag_.law_perturber_, dag_.helper_perturber_, dag_.merge_perturber_, dag_.syntax_store_,
                      dag_.model_printer_, dag_.best_model_store_, dag_.best_model_store_, dag_.random_source_,
                      dag_.primitives_, settings.dag.richter.law_permille, settings.dag.richter.helper_permille,
                      settings.dag.merge_permille) {}
