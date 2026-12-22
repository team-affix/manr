#include "value_objects/richter_mallet_manifest.hpp"

richter_mallet_manifest::richter_mallet_manifest(const richter_mallet_settings& settings)
    : kanamori_(settings.gutenberg)
    , deliberate_synthesis_perturber_(
          kanamori_.gutenberg_.dag_.random_cut_maker_, kanamori_.gutenberg_.dag_.cut_reader_,
          kanamori_.gutenberg_.wire_candidate_finder_, kanamori_.gutenberg_.wire_proposal_collector_,
          kanamori_.gutenberg_.cut_rewirer_, kanamori_.gutenberg_.dag_.cut_row_deduplicator_,
          kanamori_.gutenberg_.dag_.candidate_collector_, kanamori_.gutenberg_.dag_.gain_finder_,
          kanamori_.gutenberg_.dag_.move_acceptor_, kanamori_.gutenberg_.dag_.candidate_writer_,
          kanamori_.gutenberg_.dag_.node_cooler_, kanamori_.gutenberg_.rewiring_store_,
          kanamori_.gutenberg_.rewiring_store_, settings.deliberate_cuts)
    , model_searcher_(kanamori_.gutenberg_.dag_.model_indexer_, kanamori_.gutenberg_.dag_.vocabulary_store_,
                      kanamori_.gutenberg_.dag_.syntax_store_, deliberate_synthesis_perturber_,
                      kanamori_.gutenberg_.dag_.law_perturber_, kanamori_.gutenberg_.dag_.helper_perturber_,
                      kanamori_.gutenberg_.dag_.merge_perturber_, kanamori_.gutenberg_.dag_.syntax_store_,
                      kanamori_.gutenberg_.dag_.model_printer_, kanamori_.gutenberg_.dag_.best_model_store_,
                      kanamori_.gutenberg_.dag_.best_model_store_, kanamori_.gutenberg_.dag_.random_source_,
                      kanamori_.primitives_, settings.gutenberg.dag.richter.law_permille,
                      settings.gutenberg.dag.richter.helper_permille, settings.gutenberg.dag.merge_permille) {}
