#ifndef EPISODE_RUNNER_HPP
#define EPISODE_RUNNER_HPP

#include <algorithm>
#include <cstddef>
#include "value_objects/function_definition.hpp"
#include "debug_assert.hpp"

// Runs one episode of a search on a model: the model is put back as it was at the root, then moved on one move at a
// time, as many moves as the episode allows, and the episode is ended. Its size is told, and the model recorded, once
// it is restored and after every move. The first episode allows `first_moves` moves, and every `episodes_per_move`
// episodes one more, up to `most_moves`: the episodes grow deeper as the search goes on. Whatever chooses the moves is
// not this runner's to know.
template<typename IRestoreModel, typename IRefreshVocabulary, typename IPerturbModel, typename IGetNodeCount,
         typename IAddSize, typename IRecordModel, typename IEndEpisode>
struct episode_runner {
    episode_runner(IRestoreModel& restore_model, IRefreshVocabulary& refresh_vocabulary, IPerturbModel& perturb_model,
                   IGetNodeCount& get_node_count, IAddSize& add_size, IRecordModel& record_model,
                   IEndEpisode& end_episode, size_t first_moves, size_t episodes_per_move, size_t most_moves);
    void run_episode(const function_definition& model);
private:
    void tell_size(const function_definition& model);
    IRestoreModel& restore_model_;
    IRefreshVocabulary& refresh_vocabulary_;
    IPerturbModel& perturb_model_;
    IGetNodeCount& get_node_count_;
    IAddSize& add_size_;
    IRecordModel& record_model_;
    IEndEpisode& end_episode_;
    size_t first_moves_;
    size_t episodes_per_move_;
    size_t most_moves_;
    size_t episodes_;
};

#define EPISODE_RUNNER_TEMPLATE                                                                                      \
    template<typename IRestoreModel, typename IRefreshVocabulary, typename IPerturbModel, typename IGetNodeCount,   \
             typename IAddSize, typename IRecordModel, typename IEndEpisode>
#define EPISODE_RUNNER                                                                                               \
    episode_runner<IRestoreModel, IRefreshVocabulary, IPerturbModel, IGetNodeCount, IAddSize, IRecordModel,         \
                   IEndEpisode>

EPISODE_RUNNER_TEMPLATE
EPISODE_RUNNER::episode_runner(IRestoreModel& restore_model, IRefreshVocabulary& refresh_vocabulary,
                               IPerturbModel& perturb_model, IGetNodeCount& get_node_count, IAddSize& add_size,
                               IRecordModel& record_model, IEndEpisode& end_episode, size_t first_moves,
                               size_t episodes_per_move, size_t most_moves)
    : restore_model_(restore_model)
    , refresh_vocabulary_(refresh_vocabulary)
    , perturb_model_(perturb_model)
    , get_node_count_(get_node_count)
    , add_size_(add_size)
    , record_model_(record_model)
    , end_episode_(end_episode)
    , first_moves_(first_moves)
    , episodes_per_move_(episodes_per_move)
    , most_moves_(most_moves)
    , episodes_(0) {}

EPISODE_RUNNER_TEMPLATE
void EPISODE_RUNNER::run_episode(const function_definition& model) {
    DEBUG_ASSERT(episodes_per_move_ > 0);
    const size_t moves = std::min(most_moves_, first_moves_ + episodes_ / episodes_per_move_);
    ++episodes_;
    restore_model_.restore_model(model);
    tell_size(model);
    for (size_t made = 0; made < moves; ++made) {
        refresh_vocabulary_.refresh_vocabulary();
        perturb_model_.perturb_model(*model.expression);
        tell_size(model);
    }
    end_episode_.end_episode();
}

// Tells the model's size and records the model.
EPISODE_RUNNER_TEMPLATE
void EPISODE_RUNNER::tell_size(const function_definition& model) {
    add_size_.add_size(get_node_count_.get_node_count());
    record_model_.record_model(model);
}

#undef EPISODE_RUNNER_TEMPLATE
#undef EPISODE_RUNNER

#endif
