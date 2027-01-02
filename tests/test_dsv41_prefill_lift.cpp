// SPDX-License-Identifier: Apache-2.0
// test_dsv41_prefill_lift: BANZ_DSV41_RESUME_LADDER (addons/dsv41/include/banz/dsv41_resume_ladder.hpp), host only.
//   1. The switch: off unless the text is exactly 1.
//   2. The plan: empty wherever the ladder must not run, its end on the pieces counted from the resume point.
//   3. Exactness: a model of the window rings (each ring row knows its position and whether it was computed from right
//      inputs) runs resumed prompts piece by piece at the layers the core's rules give. The last rows, the drafter's
//      rows and every point a later chat may go on from read right rows only. A ladder one row too high must fail it.
//   4. Bounds: a 2,048 row piece from any start stays one launch in the live rings and tails; 4,096 rows need the
//      wider ones, and their card memory.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iaddons/dsv41/include -Iengine/include (see OPUS_1B_REPORT.md).
#include "banz/core/session/launch_ladder.hpp"
#include "banz/core/session/launch_rows.hpp"
#include "banz/dsv41_resume_ladder.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

namespace bc = banz::core;
namespace cs = banz::core::session;
namespace rl = banz::dsv41::resume_ladder;

int g_checks = 0, g_fails = 0;

void check(bool ok, const std::string& what) {
    ++g_checks;
    if (ok) return;
    if (++g_fails <= 20) std::printf("FAIL %s\n", what.c_str());
}

constexpr uint32_t kPiece = 2048u, kPage = 128u, kRoom = 2032u;

// What a fresh prompt runs live: 40 layers, own windows of 128 rows from layer 21 on, 160 drafter rows, value 3.
bc::PromptLadder live_ladder(uint32_t prompt_len = 0u, uint32_t turn = 0u) {
    return bc::serve_ladder(bc::PromptLadder{40u, 21u, 128u, 160u, 0u}, kRoom, 3u, kPage, prompt_len, turn);
}

void test_switch() {
    bool bad = true;
    check(!rl::parse_on(nullptr, &bad) && !bad, "unset is off");
    check(!rl::parse_on("", &bad) && !bad, "empty is off");
    check(!rl::parse_on("0", &bad) && !bad, "0 is off");
    check(rl::parse_on("1", &bad) && !bad, "1 is on");
    for (const char* t : {"2", "on", "true", "01", " 1", "1 ", "-1"}) {
        check(!rl::parse_on(t, &bad) && bad, std::string("off and named bad: ") + t);
    }
    ::unsetenv(rl::kEnvSwitch);
    check(!rl::on_from_env(), "environment unset is off");
}

void test_plan() {
    const bc::PromptLadder l = live_ladder();
    const auto plan = [&](uint32_t p, uint32_t r, uint32_t piece = kPiece, bool layers = true) {
        return rl::plan(rl::Ask{l, p, r, piece, layers, {}});
    };
    check(bc::ladder_tail_rows(l) == 160u + 19u * 128u, "the last 2,592 rows run upper layers");
    check(plan(40000u, 0u) == rl::Plan{}, "a fresh prompt keeps the core's own ladder");
    check(plan(40000u, 40000u) == rl::Plan{} && plan(40000u, 50000u) == rl::Plan{}, "nothing left to read: none");
    check(plan(40000u, 20000u, 0u) == rl::Plan{}, "no piece size: none");
    check(plan(0u, 0u) == rl::Plan{}, "an empty prompt: none");
    check(rl::plan(rl::Ask{bc::PromptLadder{}, 40000u, 20002u, kPiece, true, {}}) == rl::Plan{}, "no upper layers: none");
    check(!plan(20002u + 2592u + 2047u, 20002u).active(), "a tail one row short of a whole lower piece: none");
    check(plan(20002u + 2592u + 2048u, 20002u).active(), "a tail with one whole lower piece: on");

    // Unaligned resume 20,002 (20,002 % 256 = 34): the end lies whole pieces past it.
    const rl::Plan p = plan(40000u, 20002u);
    check(p.end == 20002u + 8u * 2048u && p.from == 40000u - 2592u, "end and start of a 19,998 row tail");
    check(p.floor == p.from + 19u * 128u && p.floor == 40000u - 160u, "a later chat goes on from the last 160 rows");
    const rl::Plan flat = plan(40000u, 20002u, kPiece, false);
    check(flat.end == p.end && flat.from == 0u && flat.floor == p.end + 19u * 128u, "without per launch layers");

    // A stop picked in the part that runs every layer moves the start down until its windows are right.
    const std::vector<uint32_t> keeps{39000u};
    const rl::Plan kept = rl::plan(rl::Ask{l, 40000u, 20002u, kPiece, true, keeps});
    check(kept.active() && kept.floor <= 39000u, "a planned stop stays at or above the floor");
    for (uint32_t r = 2u; r < 40000u; r += 14u) {
        const rl::Plan q = plan(40000u, r);
        if (!q.active()) continue;
        check((q.end - r) % kPiece == 0u && q.end > r && q.from >= q.end && q.floor <= 40000u, "grid at " + std::to_string(r));
    }
}

// The upper layers' window rings of one chat. A row a layer runs is right when its input row was right and the ring
// holds right rows for its whole window. Lower layers run every row, so their output is always right.
struct RingModel {
    struct Cell {
        int64_t pos   = -1;
        bool    right = false;
    };
    bc::PromptLadder               l;
    uint32_t                       ring;
    std::vector<std::vector<Cell>> layers;
    std::vector<bool>              top;  // each prompt row: the last layer ran it from right rows

    RingModel(const bc::PromptLadder& ladder, uint32_t piece, uint32_t prompt_len, uint32_t resume)
        : l(ladder), ring(ladder.window + piece), layers(ladder.layers - ladder.first_upper, std::vector<Cell>(ring)),
          top(prompt_len, false) {
        for (uint32_t p = resume > ring ? resume - ring : 0u; p < resume; ++p) {
            for (auto& r : layers) r[p % ring] = {p, true};
        }
    }
    // One launch of rows [a, b) up to layer `run`: all keys land first, then the rows read, as on the card.
    void launch(uint32_t a, uint32_t b, uint32_t run) {
        std::vector<bool> in(b - a, true);
        for (uint32_t j = l.first_upper; j < run; ++j) {
            auto& r = layers[j - l.first_upper];
            for (uint32_t p = a; p < b; ++p) r[p % ring] = {p, in[p - a]};
            std::vector<bool> out(b - a);
            for (uint32_t p = a; p < b; ++p) out[p - a] = in[p - a] && window_right(j, p + 1u);
            in = out;
        }
        if (run == l.layers) {
            for (uint32_t p = a; p < b; ++p) top[p] = in[p - a];
        }
    }
    // Layer j's ring holds right rows for the window that ends before position `end`.
    bool window_right(uint32_t j, uint32_t end) const {
        const auto& r = layers[j - l.first_upper];
        for (uint32_t p = end > l.window ? end - l.window : 0u; p < end; ++p) {
            if (r[p % ring].pos != int64_t(p) || !r[p % ring].right) return false;
        }
        return true;
    }
};

struct Read {
    bool     exact      = true;
    uint64_t layer_rows = 0u;  // launch rows times the layers they ran
};

// Reads prompt rows [resume, prompt_len) in pieces under `p` and checks what later steps read.
Read read_tail(const bc::PromptLadder& l, uint32_t prompt_len, uint32_t resume, uint32_t piece, const rl::Plan& p) {
    RingModel m(l, piece, prompt_len, resume);
    Read      out;
    for (uint32_t a = resume; a < prompt_len; a += piece) {
        const uint32_t            b = std::min(prompt_len, a + piece);
        std::vector<cs::BatchRow> rows(b - a);
        cs::Launch                launch;
        for (uint32_t i = 0u; i < rows.size(); ++i) {
            rows[i].position    = int32_t(a + i);
            rows[i].want_greedy = a + i + 1u == prompt_len;
            rows[i].ladder_end  = int32_t(p.end);
            rows[i].ladder_from = int32_t(p.from);
            launch.at.push_back(i);
        }
        const uint32_t cut = cs::launch_ladder_layers(l, rows.data(), launch);  // the session's own rule; 0: all
        const uint32_t run = cut == 0u ? l.layers : cut;
        m.launch(a, b, run);
        out.layer_rows += uint64_t(run) * (b - a);
    }
    for (uint32_t r = prompt_len - std::min(prompt_len - resume, l.tap_rows); r < prompt_len; ++r) out.exact = out.exact && m.top[r];
    // Every later start from the floor on that the rings still hold (the serve's truncate room is the piece less 16).
    const uint32_t reach = prompt_len > piece ? prompt_len - piece : 0u;
    for (uint32_t at = std::max({p.floor, reach, resume}); at <= prompt_len; ++at) {
        for (uint32_t j = l.first_upper; j < l.layers; ++j) out.exact = out.exact && m.window_right(j, at);
    }
    return out;
}

void test_exact_small() {
    // Every resume point and prompt length of a small model, per launch layers on and off.
    bc::PromptLadder l{7u, 3u, 4u, 5u, 5u};
    size_t           active = 0u;
    for (const uint32_t piece : {17u, 24u, 32u}) {
        for (uint32_t prompt = 30u; prompt <= 190u; prompt += 7u) {
            for (uint32_t resume = 1u; resume < prompt; ++resume) {
                for (const bool layers : {false, true}) {
                    const rl::Plan p = rl::plan(rl::Ask{l, prompt, resume, piece, layers, {}});
                    active += p.active() ? 1u : 0u;
                    const Read r = read_tail(l, prompt, resume, piece, p);
                    check(r.exact, "small: piece " + std::to_string(piece) + " prompt " + std::to_string(prompt) + " resume " +
                                       std::to_string(resume));
                    if (!p.active()) check(r.layer_rows == uint64_t(l.layers) * (prompt - resume), "small: off runs every layer");
                }
            }
        }
    }
    check(active > 1000u, "small: the ladder ran in " + std::to_string(active) + " cases");
    // The model must catch a ladder that starts too high, or the checks above prove nothing.
    const rl::Plan good = rl::plan(rl::Ask{l, 190u, 21u, 17u, true, {}});
    rl::Plan       high = good;
    high.from += 1u + 17u;
    high.end += 17u;
    check(good.active() && !read_tail(l, 190u, 21u, 17u, high).exact, "small: a ladder one piece too high is caught");
}

void test_exact_live() {
    const bc::PromptLadder l = live_ladder();
    std::printf("tail rows, resume, layer rows of all layers, with the ladder, ratio (work, not measured time)\n");
    for (const uint32_t tail : {1000u, 4000u, 4640u, 8000u, 20000u, 40000u, 100000u}) {
        for (const uint32_t resume : {20480u, 20002u}) {
            const uint32_t prompt = resume + tail;
            const rl::Plan p      = rl::plan(rl::Ask{l, prompt, resume, kPiece, true, {}});
            const Read     off    = read_tail(l, prompt, resume, kPiece, rl::Plan{});
            const Read     on     = read_tail(l, prompt, resume, kPiece, p);
            const std::string tag = std::to_string(tail) + " rows from " + std::to_string(resume);
            check(off.exact && on.exact, "live: right rows, " + tag);
            check(p.active() == (tail >= 2592u + 2048u), "live: on only past 4,640 rows, " + tag);
            check(on.layer_rows <= off.layer_rows, "live: never more work, " + tag);
            std::printf("%7u %7u %9llu %9llu %5.2f\n", tail, resume, static_cast<unsigned long long>(off.layer_rows),
                        static_cast<unsigned long long>(on.layer_rows), double(off.layer_rows) / double(on.layer_rows));
        }
    }
    // Value 3 keeps the last message's start: the floor is at or below it.
    const uint32_t         prompt = 40002u, turn = 38600u;
    const bc::PromptLadder kept = live_ladder(prompt, turn);
    const rl::Plan         p    = rl::plan(rl::Ask{kept, prompt, 20002u, kPiece, true, {}});
    check(p.active() && p.floor <= turn - turn % kPage && read_tail(kept, prompt, 20002u, kPiece, p).exact,
          "live: the kept turn start stays usable");
}

struct Tail {
    uint32_t ratio = 0u, ring = 0u;
};
struct Kv {
    uint32_t ring = 0u, window = 0u;
};
struct Views {
    std::vector<Tail> tails;
    std::vector<Kv>   kv;
};

// The rings and tails a rank sets up for a chunk of `chunk` rows (chat_memory.hpp ring_rows and tail_rows).
Views views_of(uint32_t chunk) {
    const uint32_t tail = std::max(18u, (chunk + 3u + 3u) / 4u * 4u);
    return {{{2u, tail}, {1u, tail}}, {{128u + chunk, 128u}}};
}

void test_bounds() {
    const cs::ChunkLimits now = cs::chunk_limits(views_of(2048u), 2048u, 2048u, 128u);
    bool one = true;
    for (int32_t first = 0; first < 9000; ++first) one = one && cs::piece_rows(now, first, 2048u) == 2048u;
    check(one, "2,048 rows from every start 0 to 8,999 are one piece (no cut at unaligned starts)");
    check(cs::chunk_limits(views_of(2048u), 4096u, 4096u, 128u).ring_room == 2049u, "live rings refuse a 4,096 row piece");
    check(cs::piece_rows(cs::chunk_limits(views_of(2048u), 4096u, 4096u, 128u), 20002, 4096u) <= 2051u,
          "a 4,096 row ask on live rings is cut, never overrun");
    const cs::ChunkLimits wide = cs::chunk_limits(views_of(4096u), 4096u, 4096u, 128u);
    check(cs::piece_rows(wide, 20002, 4096u) == 4096u, "4,096 rows fit rings and tails sized for them");

    // Card memory of 4,096 row pieces: 40 rings of 24 slots, 1,024 B a row, and the arena each start printed.
    constexpr uint64_t kRings = 40ull * 24ull * 2048ull * 1024ull, kArena = 3523428352ull - 1761714176ull;
    check(kArena == 1761714176ull, "the arena doubles with the rows");
    check(kRings + kArena == 3774980096ull, "3.52 GiB more a card");
    std::printf("4,096 row pieces: rings +%.2f GiB, arena +%.2f GiB a card\n", double(kRings) / double(1ull << 30),
                double(kArena) / double(1ull << 30));
}

}  // namespace

int main() {
    test_switch();
    test_plan();
    test_exact_small();
    test_exact_live();
    test_bounds();
    std::printf("test_dsv41_prefill_lift: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
