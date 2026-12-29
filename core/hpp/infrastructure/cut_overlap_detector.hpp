#ifndef CUT_OVERLAP_DETECTOR_HPP
#define CUT_OVERLAP_DETECTOR_HPP

#include "value_objects/traced_cut.hpp"

// Detects whether two cuts overlap, so that one helper could not take both: they share a node other than a leaf (a
// param, or a call with no children, which every cut may share), or either's root is an input of the other, which
// writing the one would replace. The cuts may be of different expressions, which share no node.
struct cut_overlap_detector {
    bool detect_overlap(const traced_cut& first, const traced_cut& second) const;
};

#endif
