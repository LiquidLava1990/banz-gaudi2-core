# Changelog

All notable changes to `banz-gaudi2-core` *(formerly `banz-gaudi-compiler`)* are documented in this file.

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
