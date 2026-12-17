#ifndef DAG_EVALUATION_LISTER_HPP
#define DAG_EVALUATION_LISTER_HPP

#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

// Lists every evaluation of an expression in the trace, each with the trace record it is under, the trace records in
// order and each one's evaluations outer ones first.
template<typename IGetRecords, typename IFindEvaluations>
struct dag_evaluation_lister {
    dag_evaluation_lister(IGetRecords& get_records, IFindEvaluations& find_evaluations);
    std::vector<std::pair<evaluation*, record*>> list_evaluations(const expression* listed) const;
private:
    IGetRecords& get_records_;
    IFindEvaluations& find_evaluations_;
};

#define DAG_EVALUATION_LISTER_TEMPLATE template<typename IGetRecords, typename IFindEvaluations>
#define DAG_EVALUATION_LISTER dag_evaluation_lister<IGetRecords, IFindEvaluations>

DAG_EVALUATION_LISTER_TEMPLATE
DAG_EVALUATION_LISTER::dag_evaluation_lister(IGetRecords& get_records, IFindEvaluations& find_evaluations)
    : get_records_(get_records)
    , find_evaluations_(find_evaluations) {}

DAG_EVALUATION_LISTER_TEMPLATE
std::vector<std::pair<evaluation*, record*>> DAG_EVALUATION_LISTER::list_evaluations(const expression* listed) const {
    std::vector<std::pair<evaluation*, record*>> evaluations;
    for (record& root : get_records_.get_records())
        for (evaluation* const found : find_evaluations_.find_evaluations(root, listed, {}))
            evaluations.emplace_back(found, &root);
    return evaluations;
}

#undef DAG_EVALUATION_LISTER_TEMPLATE
#undef DAG_EVALUATION_LISTER

#endif
