#ifndef RICHTER_DECOMPOSING_MANIFEST_HPP
#define RICHTER_DECOMPOSING_MANIFEST_HPP

#include "infrastructure/boolean_gate_store.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/synthesizer_eraser.hpp"
#include "synthesizers/boolean_decomposing_synthesizer.hpp"
#include "value_objects/richter_dag_manifest.hpp"
#include "value_objects/richter_decomposing_settings.hpp"

// The Richter solver over shared syntax, unchanged, beside a decomposing synthesizer built on its decision-diagram
// synthesizer, term reader and writer, definition maker, name maker and draws, with a store of its gates, ready for
// its registry. Constituents are declared in dependency order.
struct richter_decomposing_manifest {
    struct decomposing_synthesizer_t
        : boolean_decomposing_synthesizer<richter_dag_manifest::bdd_synthesizer_t, richter_dag_manifest::term_reader_t,
                                          richter_dag_manifest::term_writer_t,
                                          richter_dag_manifest::definition_maker_t, name_maker, random_source,
                                          boolean_gate_store, boolean_gate_store> {
        using boolean_decomposing_synthesizer<richter_dag_manifest::bdd_synthesizer_t,
                                              richter_dag_manifest::term_reader_t, richter_dag_manifest::term_writer_t,
                                              richter_dag_manifest::definition_maker_t, name_maker, random_source,
                                              boolean_gate_store, boolean_gate_store>::boolean_decomposing_synthesizer;
    };

    richter_decomposing_manifest(const richter_decomposing_settings& settings);

    richter_dag_manifest dag_;
    boolean_gate_store gate_store_;
    decomposing_synthesizer_t decomposing_synthesizer_;
    synthesizer_eraser<decomposing_synthesizer_t> decomposing_eraser_;
};

#endif
