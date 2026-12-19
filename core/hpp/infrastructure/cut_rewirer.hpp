#ifndef CUT_REWIRER_HPP
#define CUT_REWIRER_HPP

#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Rewires a traced cut: the cut reads the given wires in place of its edges, nodes of its expression outside it that
// do not depend on its root, in their order (then, if it reads them, the expression's arguments). Its signature
// follows, and on every row what it saw is read again, each wire's bits from its record in the row's evaluation; what
// it gave, and the steps its interior took, stay. A replacement of the rewired cut takes the cut's place and reads the
// wires. The cut itself, its root and frontier, is the one read.
struct cut_rewirer {
    traced_cut rewire_cut(const traced_cut& traced, const std::vector<node_id>& wires) const;
};

#endif
