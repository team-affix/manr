#ifndef CUT_ROW_DEDUPLICATOR_HPP
#define CUT_ROW_DEDUPLICATOR_HPP

#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_set>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/example.hpp"
#include "debug_assert.hpp"

// Reads what a cut saw as examples, one per distinct input, in the order each input is first seen: the evaluations'
// rows in turn, and in each its data rows in order. A cut inside a helper sees every row of every call, most of them
// repeats, so the repeats are dropped as they are read and never all held at once.
// Each row's inputs are read as a key of whole words, input `i` at bit `i % 64` of word `i / 64`, straight from the
// packed columns' set bits; the keys of the inputs kept so far lie end to end in one buffer, and a set of their places
// in it finds a repeat with no allocation for the row. A row is made an example only once it is known to be new.
template<typename IReadBit>
struct cut_row_deduplicator {
    cut_row_deduplicator(IReadBit& read_bit);
    std::vector<example> deduplicate_rows(const std::vector<cut_row>& rows) const;
private:
    // The keys kept so far, `key_words` words each, the last one perhaps a row's key not yet known to be new.
    struct key_buffer {
        std::vector<uint64_t> words;
        size_t key_words;
    };
    // Hashes the key at a place in the buffer.
    struct key_hasher {
        const key_buffer* buffer;
        size_t operator()(size_t place) const;
    };
    // Whether the keys at two places in the buffer are equal.
    struct key_comparer {
        const key_buffer* buffer;
        bool operator()(size_t first, size_t second) const;
    };
    using places_t = std::unordered_set<size_t, key_hasher, key_comparer>;

    static void read_keys(const columns& inputs, size_t key_words, std::vector<uint64_t>& keys);

    IReadBit& read_bit_;
};

#define CUT_ROW_DEDUPLICATOR_TEMPLATE template<typename IReadBit>
#define CUT_ROW_DEDUPLICATOR cut_row_deduplicator<IReadBit>

CUT_ROW_DEDUPLICATOR_TEMPLATE
CUT_ROW_DEDUPLICATOR::cut_row_deduplicator(IReadBit& read_bit)
    : read_bit_(read_bit) {}

CUT_ROW_DEDUPLICATOR_TEMPLATE
std::vector<example> CUT_ROW_DEDUPLICATOR::deduplicate_rows(const std::vector<cut_row>& rows) const {
    std::vector<example> kept;
    if (rows.empty()) return kept;
    const size_t input_count = rows.front().seen.inputs.bits.size();
    key_buffer buffer{.words = {}, .key_words = (input_count + 63) / 64};
    places_t places(0, key_hasher{.buffer = &buffer}, key_comparer{.buffer = &buffer});
    std::vector<uint64_t> keys;
    for (const cut_row& row : rows) {
        const columns& inputs = row.seen.inputs;
        DEBUG_ASSERT(inputs.bits.size() == input_count);
        DEBUG_ASSERT(row.seen.output.row_count == inputs.row_count);
        read_keys(inputs, buffer.key_words, keys);
        for (size_t data_row = 0; data_row < inputs.row_count; ++data_row) {
            const size_t place = places.size();
            const uint64_t* const key = keys.data() + data_row * buffer.key_words;
            buffer.words.insert(buffer.words.end(), key, key + buffer.key_words);
            if (!places.insert(place).second) {
                buffer.words.resize(place * buffer.key_words);
                continue;
            }
            std::vector<bool> read(input_count);
            for (size_t input = 0; input < input_count; ++input)
                read[input] = ((key[input / 64] >> (input % 64)) & 1) == 1;
            kept.push_back(example{.inputs = read, .output = read_bit_.read_bit(row.seen.output, data_row)});
        }
    }
    return kept;
}

// Fills `keys` with every data row's key, `key_words` words a row, visiting only the set bits of each column.
CUT_ROW_DEDUPLICATOR_TEMPLATE
void CUT_ROW_DEDUPLICATOR::read_keys(const columns& inputs, size_t key_words, std::vector<uint64_t>& keys) {
    keys.assign(inputs.row_count * key_words, 0);
    for (size_t input = 0; input < inputs.bits.size(); ++input) {
        const bit_column& column = inputs.bits[input];
        DEBUG_ASSERT(column.row_count == inputs.row_count);
        const uint64_t input_bit = uint64_t{1} << (input % 64);
        for (size_t word = 0; word < column.words.size(); ++word) {
            for (uint64_t remaining = column.words[word]; remaining != 0; remaining &= remaining - 1) {
                const size_t data_row = 64 * word + static_cast<size_t>(std::countr_zero(remaining));
                keys[data_row * key_words + input / 64] |= input_bit;
            }
        }
    }
}

CUT_ROW_DEDUPLICATOR_TEMPLATE
size_t CUT_ROW_DEDUPLICATOR::key_hasher::operator()(size_t place) const {
    size_t hash = 0;
    for (size_t word = 0; word < buffer->key_words; ++word) {
        const size_t mixed = std::hash<uint64_t>()(buffer->words[place * buffer->key_words + word]);
        hash ^= mixed + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    }
    return hash;
}

CUT_ROW_DEDUPLICATOR_TEMPLATE
bool CUT_ROW_DEDUPLICATOR::key_comparer::operator()(size_t first, size_t second) const {
    for (size_t word = 0; word < buffer->key_words; ++word)
        if (buffer->words[first * buffer->key_words + word] != buffer->words[second * buffer->key_words + word])
            return false;
    return true;
}

#undef CUT_ROW_DEDUPLICATOR_TEMPLATE
#undef CUT_ROW_DEDUPLICATOR

#endif
