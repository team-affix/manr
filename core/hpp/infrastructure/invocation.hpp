#ifndef INVOCATION_HPP
#define INVOCATION_HPP

#include <any>
#include <memory>
#include <unordered_map>
#include <vector>
#include "infrastructure/body.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/call_site.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/record.hpp"

// One run of a body on one row of arguments: a record for every node of the body. It keeps its body alive. The
// invocations its records own form a tree under it, and destroying it destroys them. The invocation alone sets a
// site: to itself when a record or a subcall is put into it, to none when a record is taken out. So an owned
// invocation and its owner cannot disagree, and what a taken record owns has no caller. Made by the invocation
// registry.
struct invocation {
    invocation(std::shared_ptr<const body> callee, std::vector<std::any> arguments);
    const std::shared_ptr<const body>& get_callee() const;
    const std::vector<std::any>& get_arguments() const;
    const call_site& get_site() const;
    record& get_record(node_id node);
    const std::unordered_map<node_id, record>& get_records() const;
    void place_record(node_id node, record placed);
    record take_record(node_id node);
    void attach_subcall(node_id node, std::unique_ptr<invocation, invocation_releaser> attached);
private:
    using map_t = std::unordered_map<node_id, record>;

    std::shared_ptr<const body> callee_;
    std::vector<std::any> arguments_;
    call_site site_;
    map_t records_;
};

#endif
