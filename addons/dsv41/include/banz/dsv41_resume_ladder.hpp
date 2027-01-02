// SPDX-License-Identifier: Apache-2.0
// BANZ_DSV41_RESUME_LADDER=1 (off by default): the prompt ladder for the uncached tail of a chat that goes on from a
// cached beginning. The core ladder (banz/core/prompt_pass.hpp) serves fresh prompts only, so a resumed chat runs all
// 40 layers on every tail row, while a fresh prompt runs layers 21 to 39 on its last rows alone. The same dependency
// bound holds from any resume point: an upper layer keeps a window of W rows of its own, so rows before the ladder's
// start feed nothing the answer or a later turn reads. No new launch shape, buffer or kernel: launches only stop at
// a layer cut fresh prompts already take.
//
// Pieces of a resumed prompt start at the resume point, which is seldom a multiple of the piece (or of 256), so the
// ladder's end lies on the grid of pieces counted from the resume point, not from row 0.
#pragma once

#include "banz/core/prompt_pass.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>

namespace banz::dsv41::resume_ladder {

inline constexpr const char* kEnvSwitch = "BANZ_DSV41_RESUME_LADDER";

// Only the literal 1 turns it on; `bad` is set for any text other than 1, 0 or empty.
inline bool parse_on(const char* text, bool* bad = nullptr) noexcept {
    const std::string_view v  = text == nullptr ? std::string_view{} : std::string_view{text};
    const bool             on = v == "1";
    if (bad != nullptr) *bad = !on && !v.empty() && v != "0";
    return on;
}

inline bool on_from_env(bool* bad = nullptr) noexcept { return parse_on(std::getenv(kEnvSwitch), bad); }

// One resumed prompt. `ladder` is what serve_ladder gives a fresh prompt of the same serve (its resume rows set).
struct Ask {
    core::PromptLadder        ladder{};
    uint32_t                  prompt_len = 0u;
    uint32_t                  resume_pos = 0u;     // the first uncached row
    uint32_t                  piece      = 0u;     // rows of a prompt piece
    bool                      per_launch = false;  // BANZ_CORE_LADDER_LAYERS above 0: launches run the layers they need
    std::span<const uint32_t> keeps{};             // stops picked before the read
};

// Rows before `end` run the lower layers only, `from` is the start before alignment (0 without per_launch) and `floor`
// the lowest position a later chat may go on from. All 0: every row runs every layer, as without the switch.
struct Plan {
    uint32_t end   = 0u;
    uint32_t from  = 0u;
    uint32_t floor = 0u;

    constexpr bool active() const noexcept { return end != 0u; }
    bool           operator==(const Plan&) const = default;
};

// The ladder of a resumed prompt; empty for a fresh prompt (the core's own ladder serves it), a prompt with nothing
// left to read, no piece size, or a tail with no whole piece before the ladder's start.
inline Plan plan(const Ask& a) noexcept {
    if (a.resume_pos == 0u || a.resume_pos >= a.prompt_len || a.piece == 0u) return {};
    const uint32_t start = core::ladder_end_keeping(a.ladder, a.prompt_len, 1u, a.keeps);
    if (start <= a.resume_pos || start - a.resume_pos < a.piece) return {};
    Plan p;
    p.end               = start - (start - a.resume_pos) % a.piece;
    const uint32_t from = a.per_launch ? core::ladder_from_keeping(a.ladder, a.prompt_len, p.end, a.keeps) : p.end;
    p.from              = a.per_launch ? from : 0u;
    p.floor             = core::resume_floor(a.ladder, from);
    return p;
}

}  // namespace banz::dsv41::resume_ladder
