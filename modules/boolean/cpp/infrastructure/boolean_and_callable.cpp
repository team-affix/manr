#include "infrastructure/boolean_and_callable.hpp"
#include "debug_assert.hpp"

bit_column boolean_and_callable::operator()(record&, size_t&, const columns& arguments) const {
    const bit_column& first = arguments.bits[0];
    const bit_column& second = arguments.bits[1];
    DEBUG_ASSERT(first.row_count == arguments.row_count && second.row_count == arguments.row_count);
    bit_column given{.row_count = arguments.row_count, .words = first.words};
    for (size_t word = 0; word < given.words.size(); ++word)
        given.words[word] &= second.words[word];
    return given;
}
