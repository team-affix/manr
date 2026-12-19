#include "infrastructure/boolean_not_callable.hpp"
#include <cstdint>
#include "debug_assert.hpp"

// Flips every word, then clears the bits past the last row again, which the flip set.
bit_column boolean_not_callable::operator()(record&, size_t&, const columns& arguments) const {
    const bit_column& negated = arguments.bits[0];
    DEBUG_ASSERT(negated.row_count == arguments.row_count);
    bit_column given{.row_count = arguments.row_count, .words = negated.words};
    for (uint64_t& word : given.words)
        word = ~word;
    const size_t used = given.row_count % 64;
    if (used != 0) given.words.back() &= (uint64_t{1} << used) - 1;
    return given;
}
