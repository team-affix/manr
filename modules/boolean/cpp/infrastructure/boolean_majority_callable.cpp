#include "infrastructure/boolean_majority_callable.hpp"
#include "debug_assert.hpp"

bit_column boolean_majority_callable::operator()(record&, size_t&, const columns& arguments) const {
    const bit_column& first = arguments.bits[0];
    const bit_column& second = arguments.bits[1];
    const bit_column& third = arguments.bits[2];
    DEBUG_ASSERT(first.row_count == arguments.row_count && second.row_count == arguments.row_count
                 && third.row_count == arguments.row_count);
    bit_column given{.row_count = arguments.row_count, .words = first.words};
    for (size_t word = 0; word < given.words.size(); ++word)
        given.words[word] = (first.words[word] & second.words[word]) | (first.words[word] & third.words[word])
                            | (second.words[word] & third.words[word]);
    return given;
}
