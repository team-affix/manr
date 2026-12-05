#ifndef ARGUMENT_ROW_RECORDING_FRAME_PUSHER_HPP
#define ARGUMENT_ROW_RECORDING_FRAME_PUSHER_HPP

#include <any>
#include <vector>
#include "value_objects/body_id.hpp"

// Records an activation's arguments as the next argument row of its body, then pushes the activation's frame.
template<typename IRecordArguments, typename IPushFrame>
struct argument_row_recording_frame_pusher {
    argument_row_recording_frame_pusher(IRecordArguments& record_arguments, IPushFrame& push_frame);
    void push_frame(body_id body, const std::vector<std::any>& arguments);
private:
    IRecordArguments& record_arguments_;
    IPushFrame& push_frame_;
};

#define ARGUMENT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE template<typename IRecordArguments, typename IPushFrame>
#define ARGUMENT_ROW_RECORDING_FRAME_PUSHER argument_row_recording_frame_pusher<IRecordArguments, IPushFrame>

ARGUMENT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE
ARGUMENT_ROW_RECORDING_FRAME_PUSHER::argument_row_recording_frame_pusher(IRecordArguments& record_arguments,
                                                                         IPushFrame& push_frame)
    : record_arguments_(record_arguments)
    , push_frame_(push_frame) {}

ARGUMENT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE
void ARGUMENT_ROW_RECORDING_FRAME_PUSHER::push_frame(body_id body, const std::vector<std::any>& arguments) {
    record_arguments_.record_arguments(body, arguments);
    push_frame_.push_frame(body, arguments);
}

#undef ARGUMENT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE
#undef ARGUMENT_ROW_RECORDING_FRAME_PUSHER

#endif
