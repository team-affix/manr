#ifndef CUT_INPUT_FINDER_HPP
#define CUT_INPUT_FINDER_HPP

#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"

// Finds a cut's inputs. Every leaf (a param, or a call with no children) takes all of its body's arguments as implicit
// inputs, so a cut that contains one reads the arguments. A call to a body is an atom: the walk never enters it.
struct cut_input_finder {
    cut_inputs find_inputs(const cut& c) const;
private:
    static void visit(const cut& c, const node* e, cut_inputs& found);
};

#endif
