#ifndef DAG_REWRITE_HPP
#define DAG_REWRITE_HPP

#include <memory>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// A law's rewrite at one place of shared syntax, ready to be written: the cut its pattern covers as read, every usage
// of the cut's root, and the rewrite made a definition over the cut's inputs. Holds a traced cut, so it has no
// `operator<=>`.
struct dag_rewrite {
    traced_cut traced;
    std::vector<dag_usage> usages;
    std::shared_ptr<const function_definition> definition;
};

#endif
