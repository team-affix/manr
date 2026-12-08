#ifndef CORE_COLLECTOR_CHOOSER_HPP
#define CORE_COLLECTOR_CHOOSER_HPP

// Chooses the core candidate collector: the constant, the projections, affine constants and the enumerated terms
// alone, so the solver relies on cut replacement itself. The benchmark compares it with the full collector.
struct core_collector_chooser {
    template<typename IFull, typename ICore>
    using chosen_t = ICore;

    template<typename IFull, typename ICore>
    static ICore& choose_collector(IFull&, ICore& core);
};

template<typename IFull, typename ICore>
ICore& core_collector_chooser::choose_collector(IFull&, ICore& core) {
    return core;
}

#endif
