#ifndef FULL_COLLECTOR_CHOOSER_HPP
#define FULL_COLLECTOR_CHOOSER_HPP

// Chooses the full candidate collector: every domain's synthesizers, solvers and composers alongside the generic enumeration.
struct full_collector_chooser {
    template<typename IFull, typename ICore>
    using chosen_t = IFull;

    template<typename IFull, typename ICore>
    static IFull& choose_collector(IFull& full, ICore&);
};

template<typename IFull, typename ICore>
IFull& full_collector_chooser::choose_collector(IFull& full, ICore&) {
    return full;
}

#endif
