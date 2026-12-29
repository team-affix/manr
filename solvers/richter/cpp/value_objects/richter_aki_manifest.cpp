#include "value_objects/richter_aki_manifest.hpp"

richter_aki_manifest::richter_aki_manifest(const richter_aki_settings& settings, const std::vector<sample>& samples)
    : oldham_(settings.oldham)
    , monte_carlo_(settings.monte_carlo)
    , odds_chooser_(monte_carlo_.chooser_)
    , root_chooser_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                    oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                    oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                    oldham_.mallet_.kanamori_.gutenberg_.dag_.node_walker_, odds_chooser_,
                    settings.oldham.mallet.gutenberg.dag.richter.cut_max_root_weight)
    , cut_grower_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_, odds_chooser_,
                  settings.oldham.mallet.gutenberg.dag.richter.cut_whole_subtree_permille,
                  settings.oldham.mallet.gutenberg.dag.richter.cut_stop_permille,
                  settings.oldham.mallet.gutenberg.dag.richter.cut_child_mean_permille,
                  settings.oldham.mallet.gutenberg.dag.richter.cut_max_depth)
    , place_store_()
    , cut_maker_(place_store_, cut_grower_)
    , rewrite_lister_(oldham_.mallet_.kanamori_.gutenberg_.dag_.law_rewriter_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.law_maker_.make_laws())
    , candidate_chooser_(oldham_.mallet_.kanamori_.gutenberg_.dag_.gain_finder_,
                         oldham_.mallet_.kanamori_.gutenberg_.dag_.annealing_store_, monte_carlo_.chooser_)
    , bdd_eraser_()
    , enumerating_eraser_()
    , helper_eraser_()
    , synthesizer_registry_(
          {bdd_eraser_.erase_synthesizer(oldham_.mallet_.kanamori_.gutenberg_.dag_.bdd_synthesizer_),
           enumerating_eraser_.erase_synthesizer(oldham_.mallet_.kanamori_.gutenberg_.dag_.enumerating_synthesizer_),
           helper_eraser_.erase_synthesizer(oldham_.mallet_.kanamori_.gutenberg_.dag_.helper_synthesizer_)})
    , candidate_collector_(synthesizer_registry_)
    , helper_registry_({helper_eraser_.erase_synthesizer(oldham_.mallet_.kanamori_.gutenberg_.dag_.helper_synthesizer_)})
    , helper_collector_(helper_registry_)
    , helper_synthesis_perturber_(cut_maker_, oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_reader_,
                                  oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_row_deduplicator_, helper_collector_,
                                  candidate_chooser_, oldham_.mallet_.kanamori_.gutenberg_.dag_.candidate_writer_,
                                  oldham_.mallet_.kanamori_.gutenberg_.dag_.node_cooler_)
    , helper_creator_(cut_maker_, oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_reader_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.partner_finder_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_indexer_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_extractor_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.wired_call_maker_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.candidate_writer_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.name_maker_)
    , wire_proposer_(odds_chooser_, oldham_.column_joiner_, oldham_.informative_wire_weigher_,
                     oldham_.mallet_.kanamori_.gutenberg_.sufficiency_tester_)
    , wire_proposer_eraser_()
    , wire_proposer_registry_({wire_proposer_eraser_.erase_proposer(wire_proposer_)})
    , wire_proposal_collector_(wire_proposer_registry_)
    , wire_chooser_(monte_carlo_.chooser_, settings.oldham.mallet.gutenberg.wire_temperature)
    , synthesis_perturber_(cut_maker_, oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_reader_,
                           oldham_.mallet_.kanamori_.gutenberg_.wire_candidate_finder_, wire_proposal_collector_,
                           wire_chooser_, oldham_.mallet_.kanamori_.gutenberg_.cut_rewirer_,
                           oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_row_deduplicator_, candidate_collector_,
                           candidate_chooser_, oldham_.mallet_.kanamori_.gutenberg_.dag_.candidate_writer_,
                           oldham_.mallet_.kanamori_.gutenberg_.dag_.node_cooler_,
                           oldham_.mallet_.kanamori_.gutenberg_.rewiring_store_,
                           oldham_.mallet_.kanamori_.gutenberg_.rewiring_store_)
    , helper_call_finder_()
    , move_lister_(rewrite_lister_, helper_call_finder_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.evaluation_lister_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.evaluation_picker_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.merge_lister_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_)
    , kind_chooser_(oldham_.mallet_.kanamori_.gutenberg_.dag_.annealing_store_, odds_chooser_,
                    settings.oldham.mallet.gutenberg.dag.richter.law_permille,
                    settings.oldham.mallet.gutenberg.dag.richter.helper_permille,
                    settings.oldham.mallet.gutenberg.dag.merge_permille, k_core_default_reuse_permille)
    , move_maker_(oldham_.mallet_.kanamori_.gutenberg_.dag_.candidate_writer_,
                  oldham_.mallet_.kanamori_.gutenberg_.dag_.call_inliner_,
                  oldham_.mallet_.kanamori_.gutenberg_.dag_.node_merger_, helper_synthesis_perturber_,
                  helper_creator_, synthesis_perturber_, odds_chooser_)
    , model_perturber_(root_chooser_, place_store_, move_lister_, kind_chooser_, move_maker_)
    , root_model_store_()
    , model_restorer_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.column_store_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_index_, root_model_store_, helper_call_finder_,
                      root_model_store_, oldham_.mallet_.kanamori_.gutenberg_.dag_.id_store_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.model_tracer_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.model_indexer_, samples,
                      settings.oldham.mallet.gutenberg.dag.richter.budget)
    , vocabulary_refresher_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                            oldham_.mallet_.kanamori_.gutenberg_.dag_.vocabulary_store_,
                            oldham_.mallet_.kanamori_.primitives_)
    , model_copier_(oldham_.mallet_.kanamori_.gutenberg_.dag_.definition_maker_)
    , best_model_()
    , best_model_recorder_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                           oldham_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_,
                           oldham_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_,
                           oldham_.mallet_.kanamori_.gutenberg_.dag_.model_printer_, model_copier_, best_model_)
    , episode_runner_(model_restorer_, vocabulary_refresher_, model_perturber_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_, monte_carlo_.sizes_,
                      best_model_recorder_, monte_carlo_.ender_, settings.move_increment,
                      settings.episodes_per_increment) {}
