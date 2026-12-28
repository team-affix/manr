#ifndef EPISODE_ENDER_HPP
#define EPISODE_ENDER_HPP

// Ends an episode of a tree search: the search takes its rewards, from the sizes the episode held, then the sizes are
// forgotten.
template<typename ITerminate, typename IClearSizes>
struct episode_ender {
    episode_ender(ITerminate& terminate, IClearSizes& clear_sizes);
    void end_episode();
private:
    ITerminate& terminate_;
    IClearSizes& clear_sizes_;
};

#define EPISODE_ENDER_TEMPLATE template<typename ITerminate, typename IClearSizes>
#define EPISODE_ENDER episode_ender<ITerminate, IClearSizes>

EPISODE_ENDER_TEMPLATE
EPISODE_ENDER::episode_ender(ITerminate& terminate, IClearSizes& clear_sizes)
    : terminate_(terminate)
    , clear_sizes_(clear_sizes) {}

EPISODE_ENDER_TEMPLATE
void EPISODE_ENDER::end_episode() {
    terminate_.terminate();
    clear_sizes_.clear();
}

#undef EPISODE_ENDER_TEMPLATE
#undef EPISODE_ENDER

#endif
