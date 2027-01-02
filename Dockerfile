# SPDX-License-Identifier: AGPL-3.0-or-later
# Slim PyTorch-free multi-stage build Dockerfile for banz-gaudi2-core.
#
# CPU-only build:
#   docker build -t banz-gaudi2-core:cpu .
# Gaudi 2 slim runtime (PyTorch-free):
#   docker build --build-arg BASE_IMAGE=vault.habana.ai/gaudi-docker/1.24.2/ubuntu24.04/habanalabs/pytorch-installer-2.13.0:latest \
#     --build-arg BUILD_JOBS=8 -t banz-gaudi2-core:gaudi2 .

ARG BASE_IMAGE=ubuntu:24.04
ARG RUNTIME_IMAGE=ubuntu:24.04
ARG BUILD_JOBS=8
ARG INCLUDE_SYNAPSE_TPC_LIB=0

FROM ${BASE_IMAGE} AS builder
SHELL ["/bin/bash", "-c"]

ARG BUILD_JOBS
ARG INCLUDE_SYNAPSE_TPC_LIB
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build pkg-config libssl-dev python3 binutils curl ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /opt/banz-gaudi2-core-src

COPY CMakeLists.txt LICENSE COMMERCIAL_LICENSE.md NOTICE README.md ARCHITECTURE.md ./
COPY cmake/ ./cmake/
COPY engine/ ./engine/
COPY addons/ ./addons/
COPY kernels/ ./kernels/
COPY tpc_kernels/ ./tpc_kernels/
COPY models/ ./models/
COPY tests/ ./tests/
COPY tools/ ./tools/
COPY arc_fw/ ./arc_fw/
COPY scripts/ ./scripts/
COPY guards/ ./guards/
COPY levers/ ./levers/

RUN set -euo pipefail; \
    mkdir -p /opt/banz-gaudi2-core/tpc_elfs; \
    if [ -x /opt/habanalabs/bin/tpc-clang ]; then \
      for src in /opt/banz-gaudi2-core-src/kernels/src/*.c /opt/banz-gaudi2-core-src/tpc_kernels/*.c; do \
        base="$(basename "$src" .c)"; \
        extra_flags=""; \
        if [ "$base" = "banz_mxfp4_weight_unpack_sram" ]; then \
          extra_flags="-mllvm --pre-RA-sched=vliw-td"; \
        elif [ "$base" = "banz_splitkv_int4_attn_bf16" ]; then \
          extra_flags="-DSKV_NO_L0CS"; \
        fi; \
        /opt/habanalabs/bin/tpc-clang -march=gaudi2 -O2 $extra_flags \
          -Wall -Wextra -Werror \
          -I/opt/banz-gaudi2-core-src/kernels/src \
          -I/opt/banz-gaudi2-core-src/kernels/common \
          -c "$src" -o "/opt/banz-gaudi2-core/tpc_elfs/${base}.o"; \
        meta4="$(readelf -x .tpc_metadata "/opt/banz-gaudi2-core/tpc_elfs/${base}.o" 2>/dev/null | awk '/0x00000000/{print substr($3,1,2); exit}')"; \
        if [ "${meta4:-00}" != "00" ]; then \
          echo "ERROR: ${base}.o has non-zero SFU LUT metadata 0x${meta4}" >&2; \
          exit 1; \
        fi; \
      done; \
    fi

RUN cmake -S /opt/banz-gaudi2-core-src -B /opt/banz-gaudi2-core-src/build/linux-x86_64 \
      -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build /opt/banz-gaudi2-core-src/build/linux-x86_64 \
      --target banz_f1 banz_dump_mme banz_gate_bench banz_dsv41_runner \
               banz_decoder_serve banz_unified_runner banz_qwen4_runner \
      -j "${BUILD_JOBS}"

RUN set -euo pipefail; \
    mkdir -p /opt/banz-gaudi2-core/bin /opt/banz-gaudi2-core/lib; \
    B="/opt/banz-gaudi2-core-src/build/linux-x86_64"; \
    cp -a "$B/libbanz_f1.so"* /opt/banz-gaudi2-core/lib/; \
    for bin in banz_dump_mme banz_gate_bench banz_dsv41_runner banz_decoder_serve banz_unified_runner banz_qwen4_runner; do \
      if [ -f "$B/$bin" ]; then install -m 0755 "$B/$bin" "/opt/banz-gaudi2-core/bin/$bin"; fi; \
    done; \
    cp -a /opt/banz-gaudi2-core-src/models /opt/banz-gaudi2-core/models; \
    cp /opt/banz-gaudi2-core-src/LICENSE /opt/banz-gaudi2-core-src/COMMERCIAL_LICENSE.md /opt/banz-gaudi2-core-src/NOTICE /opt/banz-gaudi2-core/

RUN set -euo pipefail; \
    mkdir -p /opt/habana-runtime/usr/lib/habanalabs \
             /opt/habana-runtime/opt/habanalabs/engines_fw \
             /opt/habana-runtime/opt/habanalabs/rdma-core/lib; \
    if [ -d /usr/lib/habanalabs ]; then \
      for lib in \
        libSynapse.so libhcl.so libscal.so libSynapseMme.so libTpcElfReader.so \
        libTPCFuser.so libComplexGuid.so libtpcOpsValidation.so libhl_logger.so \
        libhl_gcfg.so libhl-thunk.so libhlml.so libhl_shim.so libhl_shim_sdk.so \
        libswtools_sdk.so libsynapse_utils.so; do \
          for f in /usr/lib/habanalabs/${lib}*; do \
            if [ -e "$f" ]; then cp -a "$f" /opt/habana-runtime/usr/lib/habanalabs/; fi; \
          done; \
      done; \
      if [ "${INCLUDE_SYNAPSE_TPC_LIB}" = "1" ] && [ -f /usr/lib/habanalabs/libtpc_kernels.so ]; then \
        cp -a /usr/lib/habanalabs/libtpc_kernels.so /opt/habana-runtime/usr/lib/habanalabs/; \
      fi; \
    fi; \
    if [ -d /opt/habanalabs/engines_fw ]; then \
      cp -a /opt/habanalabs/engines_fw/*.bin /opt/habana-runtime/opt/habanalabs/engines_fw/; \
    fi; \
    if [ -d /opt/habanalabs/rdma-core/lib ]; then \
      for f in /opt/habanalabs/rdma-core/lib/libibverbshl.so* /opt/habanalabs/rdma-core/lib/libhbl.so*; do \
        if [ -e "$f" ]; then cp -a "$f" /opt/habana-runtime/opt/habanalabs/rdma-core/lib/; fi; \
      done; \
    fi

FROM ${RUNTIME_IMAGE} AS runtime
SHELL ["/bin/bash", "-c"]

LABEL org.opencontainers.image.source="https://github.com/LiquidLava1990/banz-gaudi2-core" \
      org.opencontainers.image.title="banz-gaudi2-core" \
      org.opencontainers.image.description="Bare-metal C++20 compiler and Common Core for Intel Gaudi 2 (PyTorch-free runtime)" \
      org.opencontainers.image.licenses="AGPL-3.0-or-later"

ENV DEBIAN_FRONTEND=noninteractive \
    PYTHONUNBUFFERED=1 \
    PATH="/opt/banz-gaudi2-core/bin:${PATH}" \
    LD_LIBRARY_PATH="/opt/banz-gaudi2-core/lib:/usr/lib/habanalabs:/opt/habanalabs/rdma-core/lib" \
    HABANA_SCAL_BIN_PATH="/opt/habanalabs/engines_fw" \
    RDMA_CORE_LIB="/opt/habanalabs/rdma-core/lib" \
    RDMAV_FORK_SAFE="1"

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates curl libcurl3t64-gnutls libgomp1 libgoogle-perftools4t64 liblzma5 libnl-3-200 \
    libnl-route-3-200 libssl3t64 libunwind8 libzstd1 python3 zlib1g \
    && rm -rf /var/lib/apt/lists/*

COPY --from=builder /opt/habana-runtime/ /
COPY --from=builder /opt/banz-gaudi2-core /opt/banz-gaudi2-core

RUN set -euo pipefail; \
    printf '/opt/banz-gaudi2-core/lib\n/usr/lib/habanalabs\n/opt/habanalabs/rdma-core/lib\n' > /etc/ld.so.conf.d/banz-gaudi2-core.conf; \
    ldconfig; \
    check_ldd() { if ldd "$1" | grep -q 'not found'; then echo "MISSING LIB in $1:" >&2; ldd "$1" >&2; exit 1; fi; }; \
    check_ldd /opt/banz-gaudi2-core/lib/libbanz_f1.so; \
    for b in /opt/banz-gaudi2-core/bin/banz_*; do \
      if [ -f "$b" ] && [ -x "$b" ]; then check_ldd "$b"; fi; \
    done; \
    for r in /usr/lib/habanalabs/libSynapse.so /opt/habanalabs/rdma-core/lib/libibverbshl.so.1 /opt/habanalabs/rdma-core/lib/libhbl.so.1 /usr/lib/habanalabs/libhl_shim.so /usr/lib/habanalabs/libscal.so /usr/lib/habanalabs/libhl-thunk.so; do \
      if [ -f "$r" ]; then check_ldd "$r"; fi; \
    done; \
    if python3 -c "import torch" 2>/dev/null; then echo "ERROR: torch leaked into slim runtime" >&2; exit 1; fi; \
    if command -v gcc >/dev/null 2>&1; then echo "ERROR: gcc leaked into slim runtime" >&2; exit 1; fi; \
    /opt/banz-gaudi2-core/bin/banz_dump_mme --list >/dev/null

WORKDIR /opt/banz-gaudi2-core
CMD ["/opt/banz-gaudi2-core/bin/banz_dump_mme", "--list"]
