#ifndef RICHTER_OLDHAM_MANIFEST_HPP
#define RICHTER_OLDHAM_MANIFEST_HPP

#include "infrastructure/informative_wire_ranker.hpp"
#include "infrastructure/minimum_reduct_finder.hpp"
#include "infrastructure/wire_proposer_eraser.hpp"
#include "proposers/minimum_wire_proposer.hpp"
#include "value_objects/richter_mallet_manifest.hpp"
#include "value_objects/richter_mallet_settings.hpp"

// Oldham: Mallet, whose synthesis moves weigh many cuts and write the best, with Milne's wire proposer besides: the
// smallest set of wires that determines a cut's output, among its own wires and the candidates that tell most of the
// output beside them. A node one output built (a carry) is so found as a wire of the next. Constituents are declared
// in dependency order.
struct richter_oldham_manifest {
    struct minimum_wire_proposer_t : minimum_wire_proposer<informative_wire_ranker, minimum_reduct_finder> {
        using minimum_wire_proposer<informative_wire_ranker, minimum_reduct_finder>::minimum_wire_proposer;
    };

    richter_oldham_manifest(const richter_mallet_settings& settings);

    richter_mallet_manifest mallet_;
    informative_wire_ranker informative_wire_ranker_;
    minimum_reduct_finder minimum_reduct_finder_;
    minimum_wire_proposer_t minimum_wire_proposer_;
    wire_proposer_eraser<minimum_wire_proposer_t> minimum_eraser_;
};

#endif
