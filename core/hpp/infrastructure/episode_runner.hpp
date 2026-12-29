#ifndef EPISODE_RUNNER_HPP
#define EPISODE_RUNNER_HPP

#include <cstddef>
#include "value_objects/function_definition.hpp"
#include "debug_assert.hpp"

// Runs moves of a search on a model, an episode after another: when no episode is under way the model is put back as
// it was at the root, then it is moved on one move at a time, and once it has made as many moves as the episode allows
// the episode is ended. The moves asked for may end in the middle of an episode, which the next ones go on with. The
// model's size is told, and the model recorded, once it is restored and after every move. The first
// `episodes_per_increment` episodes allow `move_increment` moves, the next as many twice that, and so on: the episodes
// grow deeper as the search goes on, by the same number of moves every so many episodes. Whatever chooses the moves is
// not this runner's to know.
template<typename IRestoreModel, typename IRefreshVocabulary, typename IPerturbModel, typename IGetNodeCount,
         typename IAddSize, typename IRecordModel, typename IEndEpisode>
struct episode_runner {
    episode_runner(IRestoreModel& restore_model, IRefreshVocabulary& refresh_vocabulary, IPerturbModel& perturb_model,
                   IGetNodeCount& get_node_count, IAddSize& add_size, IRecordModel& record_model,
                   IEndEpisode& end_episode, size_t move_increment, size_t episodes_per_increment);
    void run_moves(const function_definition& model, size_t moves);
private:
    void tell_size(const function_definition& model);
    IRestoreModel& restore_model_;
    IRefreshVocabulary& refresh_vocabulary_;
    IPerturbModel& perturb_model_;
    IGetNodeCount& get_node_count_;
    IAddSize& add_size_;
    IRecordModel& record_model_;
    IEndEpisode& end_episode_;
    size_t move_increment_;
    size_t episodes_per_increment_;
    size_t episodes_;
    size_t moves_left_;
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
                               IRecordModel& record_model, IEndEpisode& end_episode, size_t move_increment,
                               size_t episodes_per_increment)
    : restore_model_(restore_model)
    , refresh_vocabulary_(refresh_vocabulary)
    , perturb_model_(perturb_model)
    , get_node_count_(get_node_count)
    , add_size_(add_size)
    , record_model_(record_model)
    , end_episode_(end_episode)
    , move_increment_(move_increment)
    , episodes_per_increment_(episodes_per_increment)
    , episodes_(0)
    , moves_left_(0) {}

EPISODE_RUNNER_TEMPLATE
void EPISODE_RUNNER::run_moves(const function_definition& model, size_t moves) {
    DEBUG_ASSERT(move_increment_ > 0);
    DEBUG_ASSERT(episodes_per_increment_ > 0);
    for (size_t made = 0; made < moves; ++made) {
        const bool starting = moves_left_ == 0;
        if (starting) {
            moves_left_ = move_increment_ * (1 + episodes_ / episodes_per_increment_);
            ++episodes_;
            restore_model_.restore_model(model);
            tell_size(model);
        }
        refresh_vocabulary_.refresh_vocabulary();
        perturb_model_.perturb_model(*model.expression);
        tell_size(model);
        --moves_left_;
        if (moves_left_ == 0) end_episode_.end_episode();
    }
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
