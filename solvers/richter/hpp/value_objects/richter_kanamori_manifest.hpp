#ifndef RICHTER_KANAMORI_MANIFEST_HPP
#define RICHTER_KANAMORI_MANIFEST_HPP

#include <memory>
#include <vector>
#include "infrastructure/boolean_choice_callable.hpp"
#include "infrastructure/boolean_majority_callable.hpp"
#include "infrastructure/boolean_triple_xor_callable.hpp"
#include "infrastructure/dag_model_searcher.hpp"
#include "infrastructure/dag_model_printer.hpp"
#include "infrastructure/dag_syntax_store.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/richter_gutenberg_manifest.hpp"
#include "value_objects/richter_gutenberg_settings.hpp"

// Kanamori: Gutenberg, unchanged, beside a search whose vocabulary adds three primitives of three inputs each to the
// standard ones: `maj` and `xor3`, a full adder's carry and sum, and `mux`, a choice. Each costs one node, as every
// primitive does. Every move is Gutenberg's own. Constituents are declared in dependency order.
struct richter_kanamori_manifest {
    using definition_t = std::shared_ptr<const function_definition>;
    struct model_searcher_t
        : dag_model_searcher<richter_dag_manifest::model_indexer_t, vocabulary_store, dag_syntax_store,
                             richter_gutenberg_manifest::wired_synthesis_perturber_t,
                             richter_dag_manifest::law_perturber_t, richter_dag_manifest::helper_perturber_t,
                             richter_dag_manifest::merge_perturber_t, dag_syntax_store, dag_model_printer,
                             best_model_store, best_model_store, random_source> {
        using dag_model_searcher<richter_dag_manifest::model_indexer_t, vocabulary_store, dag_syntax_store,
                                 richter_gutenberg_manifest::wired_synthesis_perturber_t,
                                 richter_dag_manifest::law_perturber_t, richter_dag_manifest::helper_perturber_t,
                                 richter_dag_manifest::merge_perturber_t, dag_syntax_store, dag_model_printer,
                                 best_model_store, best_model_store, random_source>::dag_model_searcher;
    };

    richter_kanamori_manifest(const richter_gutenberg_settings& settings);

    richter_gutenberg_manifest gutenberg_;
    definition_t majority_definition_;
    definition_t triple_xor_definition_;
    definition_t choice_definition_;
    std::vector<definition_t> primitives_;
    model_searcher_t model_searcher_;
};

#endif
