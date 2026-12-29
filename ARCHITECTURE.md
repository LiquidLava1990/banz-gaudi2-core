# Banz Gaudi 2 Core Architecture

`banz-gaudi2-core` *(formerly `banz-gaudi-compiler`)* provides the standalone bare-metal Common Core, graph compiler, TPC-C/MME kernels, ARC tooling, and offline unit tests powering **[banz-gaudi2-engine](https://github.com/LiquidLava1990/banz-gaudi2-engine)** *(formerly `banz-f1-engine`)*.

## Layers

1. **Common Core (`engine/include/banz/core/`, `engine/src/core/`):**
   - Model-agnostic attention, decoder joins/chains, speculative draft helpers (`suffix_draft`, `block_drafter`, gated `dspine2`), MoE compact loops, KV paging, and serve-loop contracts (`312` core files, `0` hardcoded model-name violations).
2. **Direct-SCAL & PreparedChain v2 (`engine/src/`):**
   - Native 182-dword MME descriptor generator (`16/16` bit-exact golden shapes, zero `libSynapse.so`).
   - Single-CCB `PreparedChain v2` DAG (`256 B` CCB, `outer_bar=1`, `fences=0`, `auto_sram_activations`, `qman_delta_compaction`, `mme_b2b_no_eb`).
   - Direct `900 Gbps/card` RoCEv2 scale-up collectives with deterministic FP32 reduction.
3. **TPC-C Kernel Library (`kernels/`, `tpc_kernels/`):**
   - LUT-free Gaudi 2 TPC-C kernels (`meta4=0x00`, `.rodata=0`, `0` inner spills), including fused norm/gate/post-norm row-quant kernels (`core_fused_post_norm_row_quant_f8`), FP4 MLA KV kernels, and on-card penalty masking.
4. **Model Addon Driver (`addons/dsv41/`):**
   - TP4/EP4 DeepSeek-V4.1-Flash graph driver, Engram lookup integration, and hot-expert holder placement contract.
5. **Governance & Codegen (`tools/`, `levers/`, `guards/`):**
   - `tools/check_model_names.py` enforces model-agnostic core boundaries.
   - `tools/lever_register.py check` verifies every `BANZ_` switch is declared in `levers/register.json` (`985/985`).
   - `tools/banz_gen_kernel_layouts.cpp` regenerates `engine/src/kernel_arg_layouts.inc`.

## Hardware Control Note

On Intel Gaudi 2, the Linux + Zephyr firmware pair runs on the management/boot CPU rather than the 44 RSA-signed ARC engine scheduler cores, and MME silicon exposes no hidden INT4 or 4-bit hardware datapath behind firmware. This compiler already drives the full TPC, MME, EDMA, RoCEv2, and SCAL datapath directly from user space.
