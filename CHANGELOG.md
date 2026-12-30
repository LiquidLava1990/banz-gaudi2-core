# Changelog

All notable changes to `banz-gaudi2-core` *(formerly `banz-gaudi-compiler`)* are documented in this file.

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
