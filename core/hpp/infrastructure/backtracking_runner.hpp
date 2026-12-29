#ifndef BACKTRACKING_RUNNER_HPP
#define BACKTRACKING_RUNNER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/checkpoint.hpp"
#include "value_objects/function_definition.hpp"
#include "debug_assert.hpp"

// Runs moves of a search on one model that is never started again, yet may go back: every `checkpoint_interval`
// moves, the first among them, the model is offered as a checkpoint, and every move is a choice between going on and
// going back to one of the checkpoints. Going on has fixed odds. Going back to a checkpoint has odds only when the
// model is larger than it, and more the larger: as many as going on when the model is `tolerance_permille`
// thousandths larger than the checkpoint, twice as many at twice that, and so on. So the model strays only so far
// above the smallest models it has been, however many of its moves grow it. Going on refreshes the vocabulary and
// moves the model; going back restores the checkpoint. The model is recorded after either.
template<typename IKeepCheckpoint, typename IGetNodeCount, typename IGetCheckpointCount, typename IGetCheckpoint,
         typename IChooseOdds, typename IRestoreCheckpoint, typename IRefreshVocabulary, typename IPerturbModel,
         typename IRecordModel>
struct backtracking_runner {
    backtracking_runner(IKeepCheckpoint& keep_checkpoint, IGetNodeCount& get_node_count,
                        IGetCheckpointCount& get_checkpoint_count, IGetCheckpoint& get_checkpoint,
                        IChooseOdds& choose_odds, IRestoreCheckpoint& restore_checkpoint,
                        IRefreshVocabulary& refresh_vocabulary, IPerturbModel& perturb_model,
                        IRecordModel& record_model, size_t checkpoint_interval, size_t tolerance_permille);
    void run_moves(const function_definition& model, size_t moves);
private:
    // The odds of going on.
    static constexpr size_t k_resolution = 1000;

    IKeepCheckpoint& keep_checkpoint_;
    IGetNodeCount& get_node_count_;
    IGetCheckpointCount& get_checkpoint_count_;
    IGetCheckpoint& get_checkpoint_;
    IChooseOdds& choose_odds_;
    IRestoreCheckpoint& restore_checkpoint_;
    IRefreshVocabulary& refresh_vocabulary_;
    IPerturbModel& perturb_model_;
    IRecordModel& record_model_;
    size_t checkpoint_interval_;
    size_t tolerance_permille_;
    size_t made_;
};

#define BACKTRACKING_RUNNER_TEMPLATE                                                                                 \
    template<typename IKeepCheckpoint, typename IGetNodeCount, typename IGetCheckpointCount,                        \
             typename IGetCheckpoint, typename IChooseOdds, typename IRestoreCheckpoint,                            \
             typename IRefreshVocabulary, typename IPerturbModel, typename IRecordModel>
#define BACKTRACKING_RUNNER                                                                                          \
    backtracking_runner<IKeepCheckpoint, IGetNodeCount, IGetCheckpointCount, IGetCheckpoint, IChooseOdds,           \
                        IRestoreCheckpoint, IRefreshVocabulary, IPerturbModel, IRecordModel>

BACKTRACKING_RUNNER_TEMPLATE
BACKTRACKING_RUNNER::backtracking_runner(IKeepCheckpoint& keep_checkpoint, IGetNodeCount& get_node_count,
                                         IGetCheckpointCount& get_checkpoint_count, IGetCheckpoint& get_checkpoint,
                                         IChooseOdds& choose_odds, IRestoreCheckpoint& restore_checkpoint,
                                         IRefreshVocabulary& refresh_vocabulary, IPerturbModel& perturb_model,
                                         IRecordModel& record_model, size_t checkpoint_interval,
                                         size_t tolerance_permille)
    : keep_checkpoint_(keep_checkpoint)
    , get_node_count_(get_node_count)
    , get_checkpoint_count_(get_checkpoint_count)
    , get_checkpoint_(get_checkpoint)
    , choose_odds_(choose_odds)
    , restore_checkpoint_(restore_checkpoint)
    , refresh_vocabulary_(refresh_vocabulary)
    , perturb_model_(perturb_model)
    , record_model_(record_model)
    , checkpoint_interval_(checkpoint_interval)
    , tolerance_permille_(tolerance_permille)
    , made_(0) {}

BACKTRACKING_RUNNER_TEMPLATE
void BACKTRACKING_RUNNER::run_moves(const function_definition& model, size_t moves) {
    DEBUG_ASSERT(checkpoint_interval_ > 0);
    DEBUG_ASSERT(tolerance_permille_ > 0);
    for (size_t move = 0; move < moves; ++move) {
        const bool keeping = made_ % checkpoint_interval_ == 0;
        if (keeping) keep_checkpoint_.keep_checkpoint(model);
        ++made_;
        const size_t size = get_node_count_.get_node_count();
        const size_t kept = get_checkpoint_count_.get_checkpoint_count();
        std::vector<size_t> odds{k_resolution};
        for (size_t index = 0; index < kept; ++index) {
            const size_t kept_size = get_checkpoint_.get_checkpoint(index).size;
            const bool larger = size > kept_size && kept_size > 0;
            odds.push_back(larger ? k_resolution * (size - kept_size) * 1000 / (kept_size * tolerance_permille_) : 0);
        }
        const size_t way = choose_odds_.choose_odds(odds);
        const bool going_on = way == 0;
        if (going_on) {
            refresh_vocabulary_.refresh_vocabulary();
            perturb_model_.perturb_model(*model.expression);
        } else {
            restore_checkpoint_.restore_checkpoint(model, *get_checkpoint_.get_checkpoint(way - 1).model);
        }
        record_model_.record_model(model);
    }
}

#undef BACKTRACKING_RUNNER_TEMPLATE
#undef BACKTRACKING_RUNNER

#endif
