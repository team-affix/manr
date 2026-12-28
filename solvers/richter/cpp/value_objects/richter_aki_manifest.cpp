#include "value_objects/richter_aki_manifest.hpp"

richter_aki_manifest::richter_aki_manifest(const richter_aki_settings& settings, const std::vector<sample>& samples)
    : oldham_(settings.oldham)
    , monte_carlo_(settings.monte_carlo)
    , chooser_(monte_carlo_.chooser_, monte_carlo_.cursor_, oldham_.mallet_.kanamori_.gutenberg_.dag_.random_source_)
    , inlining_perturber_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                          oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                          oldham_.mallet_.kanamori_.gutenberg_.dag_.call_inliner_, chooser_)
    , law_applier_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.law_matcher_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_reader_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.term_writer_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.definition_maker_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.name_maker_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.gain_finder_,
                   oldham_.mallet_.kanamori_.gutenberg_.dag_.candidate_writer_, chooser_)
    , law_perturber_(law_applier_, inlining_perturber_, oldham_.mallet_.kanamori_.gutenberg_.dag_.annealing_store_,
                     chooser_, oldham_.mallet_.kanamori_.gutenberg_.dag_.law_maker_.make_laws())
    , helper_perturber_(oldham_.mallet_.kanamori_.gutenberg_.dag_.helper_reuser_,
                        oldham_.mallet_.kanamori_.gutenberg_.dag_.helper_creator_, chooser_)
    , merge_perturber_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.evaluation_lister_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.merge_partner_finder_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.node_walker_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.cascade_planner_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.move_acceptor_,
                       oldham_.mallet_.kanamori_.gutenberg_.dag_.node_merger_, chooser_)
    , model_perturber_(chooser_, law_perturber_, helper_perturber_, merge_perturber_,
                       oldham_.mallet_.deliberate_synthesis_perturber_, settings.oldham.mallet.gutenberg.dag.richter.law_permille,
                       settings.oldham.mallet.gutenberg.dag.richter.helper_permille,
                       settings.oldham.mallet.gutenberg.dag.merge_permille)
    , root_model_store_()
    , model_restorer_(oldham_.mallet_.kanamori_.gutenberg_.dag_.syntax_store_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.column_store_,
                      oldham_.mallet_.kanamori_.gutenberg_.dag_.cut_index_, root_model_store_,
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
