# Changelog

All notable changes to `banz-gaudi2-core` *(formerly `banz-gaudi-compiler`)* are documented in this file.

## [v2.2.2] - Common Core Prefill Scheduler Upgrades, Resumed-Chat Tail Ladder, Standalone Slim Dockerfile & Full CPU CI Portability

### Added
- **Common Core Prefill Scheduler Upgrades (`prefill_thermal_guard.hpp`, `batch_sched.hpp`, `batch_loop.hpp`, `decoder_serve.hpp`, `kv_slot_pool.hpp`, `kv_page_pool.cpp`, `kv_mirror.hpp`):**
  - Added opt-in `BANZ_CORE_COLD_PREFILL_CHUNK` (`[64, 4096]`, default `1024`), `BANZ_CORE_SRPT_AGING_STEPS` (`0` off), `BANZ_CORE_SRPT_SKIP_PATIENCE` (`0` off), `BANZ_CORE_HOL_BYPASS_QUOTA` (`0` off), and overflow-safe power-of-two `BANZ_CORE_PREFILL_ALIGN_GRAIN` (`[16, 1024]`, `0` off).
  - Fixed warm cache-hit misclassification in `is_cold_prefill_slot()` by comparing uncached tail length (`prompt_len - initial_resume_pos`) against `cold_prompt_threshold`.
  - Preserved `cold_prefill_isolated = true` under SRPT with bounded HOL bypass, overdue priority in `short_then_first_come()`, and guarded `pack_short_tail_prefills()` Pass 3 from hijacking forced cold turns.
  - Added `TailLadder` / `set_tail_ladder()` hook and `KvSlotPool::note_tail_ladder()` for resumed-prompt ladder tracking.
- **DeepSeek Resumed-Chat Tail Ladder (`addons/dsv41/include/banz/dsv41_resume_ladder.hpp`, `tools/banz_dsv41_runner.cpp`):** Added opt-in `BANZ_DSV41_RESUME_LADDER=1` extending upper-layer (`L21..39`) prompt ladder execution to uncached tails of resumed chats on both aligned and unaligned cache hits.
- **Standalone Slim PyTorch-Free Dockerfile (`.dockerignore`, `Dockerfile`):** Added a 2-stage `ubuntu:24.04` runtime build with `SHELL ["/bin/bash", "-c"]`, `libcurl3t64-gnutls`, strict `check_ldd` verification, and zero PyTorch or compiler toolchain in the runtime stage.

### Fixed
- **CPU CI `core_step_forms_check` (`hw_direct_scal.hpp`, `chain_stage.hpp`, `decoder_chain_card.hpp`):** Added optional `compile_tag` copied from `CompiledChainImages` into `PreparedChain` so `ChainCard::launch` dispatches deterministically after `HostEcbArena` VA reuse and out-of-order compilation.
- **CPU CI `test_core_fast_walk` (`fast_walk.cpp`):** Sorted `plain_select` fallback output by ascending `.id` on both runtime and compile-time non-AVX-512 paths to match the `fast_select` ordering contract.
- **CPU CI `test_core_full_walk` (`test_core_full_walk.cpp`):** Skipped AVX-512-only `dot_order()` cleanly on non-AVX-512 and non-x86_64 CI runners instead of failing.

### Tests
- Added unit coverage across `engine/tests/test_core_w21_spec_prefill.cpp`, `tests/test_dsv41_prefill_lift.cpp`, and `tools/test_banz_dsv41_serve.cpp`.
- Verified `test_core_step_forms` (all 6 parts including `check`: 70/70), `test_core_decoder_chain` (1-card 9,766/9,766 and 2-card 9,807/9,807), `test_core_shared_checks` (26/26), `test_core_block_drafter` (63/63), `test_core_fast_walk`, `test_core_full_walk`, `test_core_w21_spec_prefill`, `test_dsv41_prefill_lift`, and `test_banz_dsv41_serve` (1,848/1,848).

## [v2.2.1] - Production Concurrency Hardening, Host ECB Arena Reuse, Oversized Chain Splitting & Laid-Out Vision Splice

### Fixed
- **Host ECB Arena Reuse & Partial-Staging Leak Fixes (`host_ecb_arena.hpp`, `chain_stage.hpp`, `step_list_run.hpp`, `chain_engine.hpp`, `patched_chain.hpp`, `sum_chain_stage.hpp`):** Added a sorted coalescing free list and `max_bytes()` tracking in `HostEcbArena`, and released partial host images on staging rollback so sustained shape churn cannot leak or exhaust the arena.
- **Oversized Chain Auto-Splitting & Proactive Headroom (`decoder_chain.cpp`, `decoder_rank.cpp`, `banz_decoder_card.hpp`):** Automatically halves `launches_per_chain` when a step exceeds the 64 MiB ECB cap, switches `kChainSlabBytes` to 16 MiB, adds a proactive 78% soft watermark trim on single-card DP ranks, and synchronizes TP >= 2 eviction/retry decisions with `all_agree`.
- **CardRoom HBM Reclamation & Compact ECB Patching (`card_room.hpp`, `compact_ecb_patch.hpp`, `launch_keep.hpp`, `batch_loop.hpp`):** Added `CardRoom::give_back`, slot-affinity `prefix_reuse_on`, and hardened fast-path launch retention under mixed concurrency.
- **Concurrent Vision Splicing on Greedy Pick & Laid-Out Mixed Steps (`decoder_crew.hpp`/`.cpp`, `decoder_rank.hpp`/`.cpp`, `banz_mg_vision_hook.hpp`, `banz_decoder_serve.cpp`):** Added `DecoderCrew::step_picked_watched` and `StepWatch::stream_rows`, passed `run.rows` (`laid_rows`) into the splice hook, fired pre-layer-0 splicing immediately before layer 0 `pre_mixer_norm`, composed `add_taps` with existing `sync_after`, and removed unused `stream_maker`.
- **CI Portability (`tests/test_core_stage_store.cpp`):** Guarded `<immintrin.h>` and AVX-512 streaming stores for non-AVX-512 CI runners with a `std::memcpy` fallback.

### Tests
- Added `watched_stream_rows_laid_out` in `engine/tests/test_core_decoder.cpp` verifying shifted `laid_rows` indexing, pre-layer-0 splice timing, and zero cross-slot bleed (`test_core_decoder` 217/217, `test_core_decoder_serve` 117/117, `test_core_chain_stage` 334/334, `test_core_step_list_run` 70/70, `test_core_sum_chain_stage` 3619/3619, `test_core_chain_engine` 36883/36883, `test_core_stage_store` 83/83).

## [v2.2.0] - Wave-5 `DSpine2` Hardware Shuffle Fix, Bit-Exact FP4 KV + `MME_IDX=1`, Fused Router Tail Pruning & Portable CI Fixes

### Added
- **`L18a` (`cmake/ds53_l18a.cmake`):** Audited `389/389` `DSpine2` MME descriptors and `56/56` barriers (`0` faults) with direct-step layer tap guard.
- **`L18b` (`kernels/tpc/banz_dsv41_dspine2_b8_common.h`):** Fixed Gaudi 2 `v_f32_shuffle_b` lane-duplication bug inside `sum_quarter()` (`6,474/16,400 -> 0` wrong head marks); live `mean_accept` jumped `0.142 -> 2.948` (`BANZ_CORE_DSPINE2=0` default; `15.0 ms` drafter latency).
- **`L19` (`engine/include/banz/core/session/bucket_plans.hpp`, `tools/banz_dsv41_session.hpp`):** Enabled chunked prefill and Vision (`embed`, `4/4 PASS`) under `DSpine2` and pinned check-bucket chains in `hbm_slab`.
- **`L20` (`engine/include/banz/core/key_search/mme_idx.hpp`, `mme_indexer.hpp`):** Added bit-exact `BANZ_DSV41_MME_IDX=1` scoring over 4-bit KV pages (`BANZ_DSV41_KV_QUANT=1`, `8/8` exact, Vision `4/4`, `+3.53 GiB/card` free HBM; opt-in off by default due to per-tile unpack cost).
- **`L21` (`kernels/src/banz_dsv4_router_f32.c`, `banz_route_rows4_prune_f32.o`):** Fused trailing-expert pruning into the router launch (`0` extra launches, `4K 4c 245.1 / 8c 385.7 tok/s`, `+19.7%` 4c vs unfused; opt-in off by default, `4/8` parity).

### Fixed
- Guarded optional `BANZ_DSPINE2_PACK_DIR` CTests in `cmake/ds52_{l08,l11,l13}.cmake` for clean CPU CI without local packs.
- Registered `banz_dsv4_router_prune_f32.c` in `tools/banz_forge.py` and regenerated `engine/src/kernel_arg_layouts.inc` (`test_kernel_binders`).
- Stripped `server/src/` entries from standalone `guards/model_name_exceptions.txt` (`check_model_names.py`: `0 problem(s)`).

---

## [v2.1.0] - `ds52` ECB Template Patching, `hbm_shared` Hot-Decode LRU, Flat Decode Chain & Opt-In Model Levers

### Added
- **In-Place Compact MoE ECB Template Patching (`engine/include/banz/core/experts/compact_ecb_patch.hpp`):** `15,774/15,774` byte-exact images; live silicon measured `6.1-14.2 us` patch vs `793-868 us` build (`BANZ_CORE_CM_ECB_PATCH=1`).
- **Hot-Decode `hbm_shared` LRU (`engine/include/banz/core/session/bucket_plans.hpp`):** Pins hot decode buckets inside the `200 MiB` chain slab with `0` forbidden host spills (`BANZ_CORE_TIGHT_STEP_BUCKETS=1`).
- **Flat Decode Multistep Chain (`tools/banz_dsv41_multistep.hpp`):** Collapses `b=6` decode from `25` to `4` doorbells (`BANZ_CORE_MULTISTEP_CHAIN=1`), verified `8/8` exact on real Cards 0-3 silicon.
- **Opt-In Default-Off Additions:**
  - `DSpine2-b8` MME vocab head & candidate rescore lowering (`BANZ_CORE_DSPINE2=0`, `BANZ_CORE_DSPINE2_MME=0`, `574/574` winner parity).
  - Split 24-TPC on-card router kernels (`kernels/tpc/core_moe_route_24tpc_part1.c`, `_part2.c`, `BANZ_CORE_MOE_ONCARD_ROUTE=0`).
  - Skewed per-layer FP8 hot-expert allocator (`BANZ_CORE_HOT_SKEW_ALLOC=0`, `0` parity diffs).
  - Router tail pruning kernel (`kernels/src/banz_dsv4_router_prune_f32.c`, `.text = 6,144 B`) and adaptive DSA sparse top-k (`BANZ_DSV41_MOE_TAIL_PRUNE_CUMPROB=0`, `BANZ_DSV41_DSA_TOPK=512`).
  - Concurrency simulator v5 (`tools/sim_ds52/gaudi2_ds_conc_sim_v5.py`).

### Fixed
- Fixed `BANZ_DSV41_MME_ATTN_FP8_PV_COLSCALE` defaulting on to an unimplemented kernel mode; kept `BANZ_DSV41_MME_ATTN_FP8=0`.
- Fixed GCC 13 `missing-template-keyword` compile errors in `tools/banz_dsv41_dspine2_committed.hpp` and guarded `cmake/ds52_*.cmake` for portable CPU CI with no private host paths.

---

## [v2.0.0] - Common Core, Unified Decoder, `985`-Switch Registry & Clean Code v12 Hardening

### Added
- **Unified Common Core (`engine/include/banz/core/`, `engine/src/core/`):** Shared model-agnostic attention, decoder, draft, expert, chain, and serve layers (`0` model-name violations across `312` core files).
- **Lever & Switch Registry (`levers/register.json`):** Machine-verified `985/985` switches (`330` lever keys) enforced by `tools/lever_register.py check`.
- **DeepSeek-V4.1-Flash Addon Driver (`addons/dsv41/`):** TP4/EP4 graph driver, Engram helpers, hot-expert holder support, and gated experimental `DSpine2-b8` hooks (`BANZ_CORE_DSPINE2=1`, off by default).
- **Updated Model Specs (`models/`):** Added `deepseek_v4_1_flash_1214.json` and `card_ready/muse_glimmer.spec.json` (with 5-layer `block_drafter`).
- **Fused Post-Norm Row-Quant Simulation:** Added `core_fused_post_norm_row_quant_f8` software simulation (`engine/tests/functional_port.hpp`) and span descriptor (`engine/src/core/player/kernel_spans.cpp`).

### Fixed
- Refused repeated `RankDriver::compile()` on an already-compiled driver instance (`addons/dsv41/src/dsv41_driver.cpp`).
- Regenerated `engine/src/kernel_arg_layouts.inc` (`test_kernel_binders`).
- Updated `tests/test_suffix_index_models.py` for shared `read_spec_switches()` delegation.
- Scrubbed private paths, IPs, internal scratch notes, and assistant references; fixed all `13` Python subprocess timeout/stdin Clean Code v12 findings (`0` remaining; pre-existing legacy function-size/complexity items deferred).
