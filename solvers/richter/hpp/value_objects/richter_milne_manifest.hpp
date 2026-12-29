#ifndef RICHTER_MILNE_MANIFEST_HPP
#define RICHTER_MILNE_MANIFEST_HPP

#include "infrastructure/minimum_reduct_finder.hpp"
#include "infrastructure/column_joiner.hpp"
#include "infrastructure/informative_wire_ranker.hpp"
#include "infrastructure/informative_wire_weigher.hpp"
#include "infrastructure/wire_proposer_eraser.hpp"
#include "proposers/minimum_wire_proposer.hpp"
#include "value_objects/richter_gutenberg_settings.hpp"
#include "value_objects/richter_kanamori_manifest.hpp"

// Milne: Kanamori, unchanged, with one more wire proposer for its search: the smallest set of wires that determines
// a cut's output, searched by size among the cut's current wires and the candidates that tell most of the output
// beside them (Lehmann takes the newest instead), where the random and
// extending proposers trim a large set one wire at a time and so may keep wires that only tell the rows apart. The
// start model is Kanamori's own. Constituents are declared in dependency order.
struct richter_milne_manifest {
    struct informative_wire_ranker_t : informative_wire_ranker<informative_wire_weigher> {
        using informative_wire_ranker<informative_wire_weigher>::informative_wire_ranker;
    };
    struct minimum_wire_proposer_t
        : minimum_wire_proposer<column_joiner, informative_wire_ranker_t, minimum_reduct_finder> {
        using minimum_wire_proposer<column_joiner, informative_wire_ranker_t,
                                    minimum_reduct_finder>::minimum_wire_proposer;
    };

    richter_milne_manifest(const richter_gutenberg_settings& settings);

    richter_kanamori_manifest kanamori_;
    column_joiner column_joiner_;
    informative_wire_weigher informative_wire_weigher_;
    informative_wire_ranker_t informative_wire_ranker_;
    minimum_reduct_finder minimum_reduct_finder_;
    minimum_wire_proposer_t minimum_wire_proposer_;
    wire_proposer_eraser<minimum_wire_proposer_t> minimum_eraser_;
};

#endif
