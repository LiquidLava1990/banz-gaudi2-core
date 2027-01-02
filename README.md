# Banz Gaudi 2 Core

[![CI](https://github.com/LiquidLava1990/banz-gaudi2-core/actions/workflows/ci.yml/badge.svg)](https://github.com/LiquidLava1990/banz-gaudi2-core/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/LiquidLava1990/banz-gaudi2-core?display_name=tag)](https://github.com/LiquidLava1990/banz-gaudi2-core/releases/tag/v2.2.2)
[![License: AGPL-3.0 + Commercial](https://img.shields.io/badge/License-AGPL--3.0%20%2B%20Commercial-blue.svg)](./COMMERCIAL_LICENSE.md)
[![Hardware: Intel Gaudi 2](https://img.shields.io/badge/Hardware-Intel%20Gaudi%202-0071C5.svg)](#verified-silicon-highlights)

**Bare-metal graph compiler, unified Common Core (`engine/include/banz/core/`), native 182-dword MME descriptor codegen, LUT-free Gaudi 2 TPC-C kernels, `PreparedChain v2` (`24-SOB SM1`), ARC tooling, and direct RoCEv2 collectives for Intel Gaudi 2.**

`banz-gaudi2-core` *(formerly `banz-gaudi-compiler`)* compiles and dispatches neural-network execution graphs directly onto Intel Gaudi 2 hardware engines (4 MME cores, 24 TPC cores, 5 compute EDMA engines, and 21 internal 100 Gbps RoCEv2 NICs) over user-space `libscal.so` queues with **zero PyTorch and zero SynapseAI `synLaunch`**.

> Looking for the complete end-to-end LLM + Vision serving stack (Rust OpenAI/Anthropic HTTP/SSE server, sticky DP4 router, `64 GiB` host KV offload, portable live launch configs, and `real-work-llm-bench` results)? See **[banz-gaudi2-engine](https://github.com/LiquidLava1990/banz-gaudi2-engine)** *(formerly `banz-f1-engine`)*.

## Verified Silicon Highlights (`ds53` & Wave 48, `0/8` Uncorrected ECC)

- **Common Core governance:** `1,005` switches read (`985` registered + `20` announced, `330` lever keys), `0` model-name violations across `299` core files (`313` in engine repo).
- **Prefill scheduler & resumed-chat tail ladder (`v2.2.2`):** Warm-hit `is_cold_prefill_slot()` fix (checks uncached tokens instead of total prompt length), starvation-free SRPT aging and skip-patience, bounded HOL bypass quota, power-of-two prefill alignment grain, configurable cold prefill chunk, `KvSlotPool::note_tail_ladder()` / `set_tail_ladder()` hook, and standalone slim PyTorch-free Dockerfile.
- **DeepSeek-V4.1-Flash-1214 TP4 (`ds53`, `262K` ctx, `8/8` exact parity, Vision `4/4 PASS`):** `160.3 tok/s` (`4K 1c`, `+8.7%` vs `ds51`), `232.7 tok/s` (`4K 4c`, `+15.0%`), `379.7 tok/s` (`4K 8c`), `486.6 tok/s` (`4K 12c`), `570.1 tok/s` (`4K 16c`, `+8.4%` vs `ds52`), `90.4 tok/s` (`40K 1c`, `+29.1%` vs `ds51`), `133.5 tok/s` (`40K 2c`, `+13.0%`).
- **Wave-5 silicon fixes (opt-in off by default):** `L18b` `sum_quarter()` shuffle fix lifted live `DSpine2` `mean_accept` `0.142 -> 2.948` (`L19` fixed Vision `4/4` + 5K prefill; `15.0 ms` drafter latency); `L20` bit-exact `MME_IDX=1` over 4-bit KV pages (`+3.53 GiB/card` free HBM, `8/8` exact, Vision `4/4`); `L21` zero-overhead fused router prune (`4K 4c 245.1 / 8c 385.7 tok/s`, `4/8` parity).
- **Muse-Glimmer-1.5-30B DP4 (`G4`, `262K` ctx, Vision `5/5 PASS`):** `853.3 tok/s` (`4K 16c`), `715.3 tok/s` (`4K 8c`), `525.0 tok/s` (`14K 8c`); single-card `G4` lifted `40K 1c` `+22.8%` (`49.1 tok/s`) and cut `4K 4c` mid TTFT `-42.9%` (`2.54s`).
- **Qwen4-35B-A3B (`524K` ctx, Vision PASS):** `357.3 / 305.9 / 256.5 tok/s` live fused spec (`1,342.8 tok/s` bare `B=32`).
- **GLM-5.3-Flash TP4 (`256K` ctx):** `237.8 / 204.0 tok/s` DFlash2 solo, `796.1 tok/s` bare `B=32`.
- **Weight-agnostic design:** Live Wave 48 benchmarks for DeepSeek-V4.1-Flash-1214 and Muse-Glimmer-1.5-30B ran on abliterated checkpoints; upstream base checkpoints, fine-tuned weights, and `--overlay` packs share identical shapes and identical speed. No abliteration patches or weights are included.
- **Experimental `DSpine2-b8` hooks:** Gated behind `BANZ_CORE_DSPINE2=1` (default off; `242` live drafts executed with `0` ECC, pending MME + direct-RoCE lowering).

## Build & Verify (CPU-Only, No Gaudi Hardware Required)

```bash
sudo apt-get install -y cmake ninja-build g++ python3 python3-pytest python3-numpy python3-regex python3-jinja2
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
ctest --test-dir build --output-on-failure -E "^(test_weight_upload|core_engine_dry_.*|dirty_state_sim_.*|lever_register_check)$"
python3 tools/check_model_names.py
python3 tools/banz_codegen_tpc.py --self-test
```

*(Full `985`-switch validation via `tools/lever_register.py check` runs in [banz-gaudi2-engine](https://github.com/LiquidLava1990/banz-gaudi2-engine), which includes `server/`, `deploy/`, and `scripts/`.)*

## Key Directories

- `engine/` - Common Core (`include/banz/core/`, `src/core/`), Direct-SCAL runtime, native MME descriptor codegen, `PreparedChain v2`, RoCEv2 collectives, and unit tests.
- `addons/dsv41/` - DeepSeek-V4.1-Flash TP4/EP4 driver, Engram helpers, and benchmarks.
- `kernels/` & `tpc_kernels/` - LUT-free Gaudi 2 TPC-C kernels (`meta4=0x00`, `.rodata=0`, `0` inner spills), including `core_fused_post_norm_row_quant_f8`.
- `arc_fw/` - ARC ABI verification scripts and host simulators (no proprietary vendor firmware binaries).
- `levers/` - Machine-checked `register.json` (`985/985` switches) and generated `SPEED_LEVERS.md`.
- `models/` - Declarative model specs including `deepseek_v4_1_flash_1214.json` and `card_ready/muse_glimmer.spec.json`.
- `tools/` - `.bnzw` packer (`banz_pack.py`), inspector (`banz_forge.py`), TPC codegen (`banz_codegen_tpc.py`), layout generator (`banz_gen_kernel_layouts.cpp`), and governance checkers.

## Licensing

Dual-licensed under **AGPL-3.0-or-later** ([LICENSE](./LICENSE)) and a **Commercial License** ([COMMERCIAL_LICENSE.md](./COMMERCIAL_LICENSE.md)). Third-party permissive notices remain in [NOTICE](./NOTICE).
