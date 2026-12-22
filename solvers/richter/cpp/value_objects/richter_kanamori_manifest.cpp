#include "value_objects/richter_kanamori_manifest.hpp"

richter_kanamori_manifest::richter_kanamori_manifest(const richter_gutenberg_settings& settings)
    : gutenberg_(settings)
    , majority_definition_(gutenberg_.dag_.primitive_maker_.make_primitive("maj", 3, boolean_majority_callable()))
    , triple_xor_definition_(
          gutenberg_.dag_.primitive_maker_.make_primitive("xor3", 3, boolean_triple_xor_callable()))
    , choice_definition_(gutenberg_.dag_.primitive_maker_.make_primitive("mux", 3, boolean_choice_callable()))
    , primitives_{gutenberg_.dag_.and_definition_, gutenberg_.dag_.or_definition_, gutenberg_.dag_.xor_definition_,
                  gutenberg_.dag_.not_definition_, gutenberg_.dag_.true_definition_,
                  gutenberg_.dag_.false_definition_, majority_definition_, triple_xor_definition_,
                  choice_definition_}
    , model_searcher_(gutenberg_.dag_.model_indexer_, gutenberg_.dag_.vocabulary_store_, gutenberg_.dag_.syntax_store_,
                      gutenberg_.wired_synthesis_perturber_, gutenberg_.dag_.law_perturber_,
                      gutenberg_.dag_.helper_perturber_, gutenberg_.dag_.merge_perturber_,
                      gutenberg_.dag_.syntax_store_, gutenberg_.dag_.model_printer_,
                      gutenberg_.dag_.best_model_store_, gutenberg_.dag_.best_model_store_,
                      gutenberg_.dag_.random_source_, primitives_, settings.dag.richter.law_permille,
                      settings.dag.richter.helper_permille, settings.dag.merge_permille) {}
