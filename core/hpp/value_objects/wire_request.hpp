#ifndef WIRE_REQUEST_HPP
#define WIRE_REQUEST_HPP

#include <compare>
#include <vector>
#include "value_objects/cut_row.hpp"
#include "value_objects/node_id.hpp"

// What a wire proposer is given for one cut, and nothing of the model: the candidates for a wire (the nodes of the
// cut's expression outside the cut that do not depend on its root), the cut's current wires (its edges), and its
// rows, on which a candidate's column is its record's bits and the cut's output is what the cut gave. When the cut
// reads its expression's arguments, every set of wires is read with them. The vectors are the caller's, alive while
// the request is.
struct wire_request {
    const std::vector<node_id>* candidates;
    const std::vector<node_id>* current;
    const std::vector<cut_row>* rows;
    bool reads_arguments;
    auto operator<=>(const wire_request&) const = default;
};

#endif
