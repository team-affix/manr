#ifndef MOVE_KIND_HPP
#define MOVE_KIND_HPP

// The kinds of move made at a place, in the order they are offered: a law that never grows the model, a law that may
// (or inlining the place's call), a merge, reusing a helper, creating one, and cut replacement.
enum struct move_kind { nongrowing_law, growing_law, merge, reuse, create, synthesis };

#endif
