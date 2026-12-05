#include "infrastructure/trace.hpp"

trace::trace()
    : columns_()
    , arguments_() {}

void trace::record_output(body_id body, const node* e, const std::any& value) {
    columns_[body][e].push_back(value);
}

void trace::record_arguments(body_id body, const std::vector<std::any>& arguments) {
    arguments_[body].push_back(arguments);
}

const std::vector<std::any>& trace::get_column(body_id body, const node* e) const {
    return columns_.at(body).at(e);
}

const std::vector<std::vector<std::any>>& trace::get_arguments(body_id body) const {
    return arguments_.at(body);
}
