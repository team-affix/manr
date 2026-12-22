#ifndef RICHTER_MALLET_MANIFEST_HPP
#define RICHTER_MALLET_MANIFEST_HPP

#include "infrastructure/dag_deliberate_synthesis_perturber.hpp"
#include "infrastructure/dag_model_searcher.hpp"
#include "value_objects/richter_kanamori_manifest.hpp"
#include "value_objects/richter_mallet_settings.hpp"

// Mallet: Kanamori with deliberate synthesis: a synthesis move weighs many cuts, each read with its own wires and with
// every set the proposers propose, finds every candidate's gain on scratch and writes only the best, where Kanamori's
// writes one candidate of one random cut. Its laws, helper moves and merges are Kanamori's. It makes far fewer moves a
// second, each looked for harder. Constituents are declared in dependency order.
struct richter_mallet_manifest {
    using gutenberg_t = richter_gutenberg_manifest;
    struct deliberate_synthesis_perturber_t
        : dag_deliberate_synthesis_perturber<
              richter_dag_manifest::random_cut_maker_t, richter_dag_manifest::cut_reader_t,
              gutenberg_t::wire_candidate_finder_t, gutenberg_t::wire_proposal_collector_t, cut_rewirer,
              richter_dag_manifest::cut_row_deduplicator_t, richter_dag_manifest::candidate_collector_t,
              richter_dag_manifest::gain_finder_t, richter_dag_manifest::move_acceptor_t,
              richter_dag_manifest::candidate_writer_t, richter_dag_manifest::node_cooler_t, rewiring_store,
              rewiring_store> {
        using dag_deliberate_synthesis_perturber<
            richter_dag_manifest::random_cut_maker_t, richter_dag_manifest::cut_reader_t,
            gutenberg_t::wire_candidate_finder_t, gutenberg_t::wire_proposal_collector_t, cut_rewirer,
            richter_dag_manifest::cut_row_deduplicator_t, richter_dag_manifest::candidate_collector_t,
            richter_dag_manifest::gain_finder_t, richter_dag_manifest::move_acceptor_t,
            richter_dag_manifest::candidate_writer_t, richter_dag_manifest::node_cooler_t, rewiring_store,
            rewiring_store>::dag_deliberate_synthesis_perturber;
    };
    struct model_searcher_t
        : dag_model_searcher<richter_dag_manifest::model_indexer_t, vocabulary_store, dag_syntax_store,
                             deliberate_synthesis_perturber_t, richter_dag_manifest::law_perturber_t,
                             richter_dag_manifest::helper_perturber_t, richter_dag_manifest::merge_perturber_t,
                             dag_syntax_store, dag_model_printer, best_model_store, best_model_store,
                             random_source> {
        using dag_model_searcher<richter_dag_manifest::model_indexer_t, vocabulary_store, dag_syntax_store,
                                 deliberate_synthesis_perturber_t, richter_dag_manifest::law_perturber_t,
                                 richter_dag_manifest::helper_perturber_t, richter_dag_manifest::merge_perturber_t,
                                 dag_syntax_store, dag_model_printer, best_model_store, best_model_store,
                                 random_source>::dag_model_searcher;
    };

    richter_mallet_manifest(const richter_mallet_settings& settings);

    richter_kanamori_manifest kanamori_;
    deliberate_synthesis_perturber_t deliberate_synthesis_perturber_;
    model_searcher_t model_searcher_;
};

#endif
