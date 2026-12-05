#ifndef CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER_HPP
#define CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER_HPP

#include <any>
#include <vector>
#include "value_objects/body_id.hpp"

// Appends an activation's arguments as the next input row of its context, then pushes the activation's frame.
template<typename IAppendContextInputRow, typename IPushFrame>
struct context_input_row_recording_frame_pusher {
    context_input_row_recording_frame_pusher(IAppendContextInputRow& append_context_input_row, IPushFrame& push_frame);
    void push_frame(body_id body, const std::vector<std::any>& arguments);
private:
    IAppendContextInputRow& append_context_input_row_;
    IPushFrame& push_frame_;
};

#define CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE template<typename IAppendContextInputRow, typename IPushFrame>
#define CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER \
    context_input_row_recording_frame_pusher<IAppendContextInputRow, IPushFrame>

CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE
CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER::context_input_row_recording_frame_pusher(
    IAppendContextInputRow& append_context_input_row, IPushFrame& push_frame)
    : append_context_input_row_(append_context_input_row)
    , push_frame_(push_frame) {}

CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE
void CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER::push_frame(body_id body, const std::vector<std::any>& arguments) {
    append_context_input_row_.append_context_input_row(body, arguments);
    push_frame_.push_frame(body, arguments);
}

#undef CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER_TEMPLATE
#undef CONTEXT_INPUT_ROW_RECORDING_FRAME_PUSHER

#endif
