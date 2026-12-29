#ifndef PLACED_MODEL_PERTURBER_HPP
#define PLACED_MODEL_PERTURBER_HPP

#include <optional>
#include <utility>
#include "value_objects/expression.hpp"
#include "value_objects/move_kind.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/placed_moves.hpp"

// Makes one move of shared syntax at a place, every step a choice offering only what is valid there. The place, a node
// of the model or a helper, is chosen first and kept for the cut makers of the moves that grow a cut from it. Then
// what can be made there is listed, a kind of move is chosen among those that can, and a move of that kind is made.
// Returns whether the model changed.
template<typename IChooseRoot, typename ISetPlace, typename IListMoves, typename IChooseKind, typename IMakeMove>
struct placed_model_perturber {
    placed_model_perturber(IChooseRoot& choose_root, ISetPlace& set_place, IListMoves& list_moves,
                           IChooseKind& choose_kind, IMakeMove& make_move);
    bool perturb_model(expression& model);
private:
    IChooseRoot& choose_root_;
    ISetPlace& set_place_;
    IListMoves& list_moves_;
    IChooseKind& choose_kind_;
    IMakeMove& make_move_;
};

#define PLACED_MODEL_PERTURBER_TEMPLATE                                                                              \
    template<typename IChooseRoot, typename ISetPlace, typename IListMoves, typename IChooseKind, typename IMakeMove>
#define PLACED_MODEL_PERTURBER placed_model_perturber<IChooseRoot, ISetPlace, IListMoves, IChooseKind, IMakeMove>

PLACED_MODEL_PERTURBER_TEMPLATE
PLACED_MODEL_PERTURBER::placed_model_perturber(IChooseRoot& choose_root, ISetPlace& set_place, IListMoves& list_moves,
                                               IChooseKind& choose_kind, IMakeMove& make_move)
    : choose_root_(choose_root)
    , set_place_(set_place)
    , list_moves_(list_moves)
    , choose_kind_(choose_kind)
    , make_move_(make_move) {}

PLACED_MODEL_PERTURBER_TEMPLATE
bool PLACED_MODEL_PERTURBER::perturb_model(expression& model) {
    const std::optional<std::pair<expression*, node_id>> place = choose_root_.choose_root();
    if (!place.has_value()) return false;
    expression& e = *place.value().first;
    const node_id id = place.value().second;
    set_place_.set_place(&e, id);
    placed_moves moves = list_moves_.list_moves(e, id);
    const move_kind kind = choose_kind_.choose_kind(moves);
    return make_move_.make_move(kind, moves, model, e, id);
}

#undef PLACED_MODEL_PERTURBER_TEMPLATE
#undef PLACED_MODEL_PERTURBER

#endif
