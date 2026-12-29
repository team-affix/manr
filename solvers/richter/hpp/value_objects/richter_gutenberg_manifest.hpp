#ifndef RICHTER_GUTENBERG_MANIFEST_HPP
#define RICHTER_GUTENBERG_MANIFEST_HPP

#include "infrastructure/bit_reader.hpp"
#include "infrastructure/cut_rewirer.hpp"
#include "infrastructure/dag_model_printer.hpp"
#include "infrastructure/dag_model_searcher.hpp"
#include "infrastructure/dag_syntax_store.hpp"
#include "infrastructure/dag_wire_candidate_finder.hpp"
#include "infrastructure/dag_wired_synthesis_perturber.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/rewiring_store.hpp"
#include "infrastructure/sufficiency_tester.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "infrastructure/wire_chooser.hpp"
#include "infrastructure/wire_proposal_collector.hpp"
#include "infrastructure/wire_proposer_eraser.hpp"
#include "infrastructure/wire_proposer_registry.hpp"
#include "infrastructure/wire_trimmer.hpp"
#include "proposers/extending_wire_proposer.hpp"
#include "proposers/keeping_wire_proposer.hpp"
#include "proposers/random_wire_proposer.hpp"
#include "value_objects/richter_dag_manifest.hpp"
#include "value_objects/richter_gutenberg_settings.hpp"

// Gutenberg: the Richter solver over shared syntax, unchanged, beside a search whose synthesis move rewires its cuts:
// the wire candidates of a cut are found, the registered proposers propose sets of them, one is chosen by how few wires
// it has, and the cut is synthesized from the chosen wires. The keeping proposer is registered here; the random and
// extending ones are made here and registered by whoever drives the search. Every other move is the solver's own.
// Constituents are declared in dependency order.
struct richter_gutenberg_manifest {
    struct wire_candidate_finder_t : dag_wire_candidate_finder<dag_syntax_store> {
        using dag_wire_candidate_finder<dag_syntax_store>::dag_wire_candidate_finder;
    };
    struct sufficiency_tester_t : sufficiency_tester<bit_reader> {
        using sufficiency_tester<bit_reader>::sufficiency_tester;
    };
    struct wire_trimmer_t : wire_trimmer<random_source, sufficiency_tester_t> {
        using wire_trimmer<random_source, sufficiency_tester_t>::wire_trimmer;
    };
    struct random_wire_proposer_t : random_wire_proposer<random_source, sufficiency_tester_t, wire_trimmer_t> {
        using random_wire_proposer<random_source, sufficiency_tester_t, wire_trimmer_t>::random_wire_proposer;
    };
    struct extending_wire_proposer_t : extending_wire_proposer<random_source, wire_trimmer_t> {
        using extending_wire_proposer<random_source, wire_trimmer_t>::extending_wire_proposer;
    };
    struct wire_proposal_collector_t : wire_proposal_collector<wire_proposer_registry> {
        using wire_proposal_collector<wire_proposer_registry>::wire_proposal_collector;
    };
    struct wire_chooser_t : wire_chooser<richter_dag_manifest::weighted_chooser_t> {
        using wire_chooser<richter_dag_manifest::weighted_chooser_t>::wire_chooser;
    };
    struct wired_synthesis_perturber_t
        : dag_wired_synthesis_perturber<
              richter_dag_manifest::random_cut_maker_t, richter_dag_manifest::cut_reader_t, wire_candidate_finder_t,
              wire_proposal_collector_t, wire_chooser_t, cut_rewirer, richter_dag_manifest::cut_row_deduplicator_t,
              richter_dag_manifest::candidate_collector_t, richter_dag_manifest::candidate_chooser_t,
              richter_dag_manifest::candidate_writer_t, richter_dag_manifest::node_cooler_t, rewiring_store,
              rewiring_store> {
        using dag_wired_synthesis_perturber<
            richter_dag_manifest::random_cut_maker_t, richter_dag_manifest::cut_reader_t, wire_candidate_finder_t,
            wire_proposal_collector_t, wire_chooser_t, cut_rewirer, richter_dag_manifest::cut_row_deduplicator_t,
            richter_dag_manifest::candidate_collector_t, richter_dag_manifest::candidate_chooser_t,
            richter_dag_manifest::candidate_writer_t, richter_dag_manifest::node_cooler_t, rewiring_store,
            rewiring_store>::dag_wired_synthesis_perturber;
    };
    struct model_searcher_t
        : dag_model_searcher<richter_dag_manifest::model_indexer_t, vocabulary_store, dag_syntax_store,
                             wired_synthesis_perturber_t, richter_dag_manifest::law_perturber_t,
                             richter_dag_manifest::helper_perturber_t, richter_dag_manifest::merge_perturber_t,
                             dag_syntax_store, dag_model_printer, best_model_store, best_model_store,
                             random_source> {
        using dag_model_searcher<richter_dag_manifest::model_indexer_t, vocabulary_store, dag_syntax_store,
                                 wired_synthesis_perturber_t, richter_dag_manifest::law_perturber_t,
                                 richter_dag_manifest::helper_perturber_t, richter_dag_manifest::merge_perturber_t,
                                 dag_syntax_store, dag_model_printer, best_model_store, best_model_store,
                                 random_source>::dag_model_searcher;
    };

    richter_gutenberg_manifest(const richter_gutenberg_settings& settings);

    richter_dag_manifest dag_;
    wire_candidate_finder_t wire_candidate_finder_;
    sufficiency_tester_t sufficiency_tester_;
    wire_trimmer_t wire_trimmer_;
    keeping_wire_proposer keeping_wire_proposer_;
    random_wire_proposer_t random_wire_proposer_;
    extending_wire_proposer_t extending_wire_proposer_;
    wire_proposer_eraser<keeping_wire_proposer> keeping_eraser_;
    wire_proposer_eraser<random_wire_proposer_t> random_eraser_;
    wire_proposer_eraser<extending_wire_proposer_t> extending_eraser_;
    wire_proposer_registry wire_proposer_registry_;
    wire_proposal_collector_t wire_proposal_collector_;
    wire_chooser_t wire_chooser_;
    cut_rewirer cut_rewirer_;
    rewiring_store rewiring_store_;
    wired_synthesis_perturber_t wired_synthesis_perturber_;
    model_searcher_t model_searcher_;
};

#endif
