#include "util.h"
#include <generator>

namespace xirc {
std::generator<std::string_view> text_chunks(std::string_view sv, size_t chunk_size) {
    while (sv.size() > chunk_size) {
        size_t cut_point = chunk_size;
        bool cut_on_space = false;

        // Search for a space to break on
        while (cut_point > 0 && sv[cut_point] != ' ') {
            --cut_point;
        }

        if (cut_point > 0) {
            cut_on_space = true;
        } else {
            cut_point = chunk_size;
            // No space found, break on codepoint instead
            while (cut_point > 0 && (sv[cut_point] & 0b11000000) == 0b10000000) {
                // Past the cut is a continuation byte, we cannot cut here
                --cut_point;
            }
        }

        if (cut_point == 0) {
            // No cut possible
            co_return;
        }

        co_yield sv.substr(0, cut_point);
        sv.remove_prefix(cut_point + (cut_on_space ? 1 : 0));
    }

    // Last chunk, which may or may not be smaller than chunk_size
    co_yield sv;
}
}
