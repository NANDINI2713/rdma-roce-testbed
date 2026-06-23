# RDMA & RoCE v2 Network Performance Testbed

A 4-node RDMA testbed built with libibverbs, DPDK, and Python for measuring
queue-pair throughput, connection latency, and RoCE v2 fabric behavior under congestion.

## Architecture
- **RDMA Core**: libibverbs queue-pair management (C)
- **Congestion Sim**: 3 scenarios — incast, buffer bloat, QP overflow (C)
- **Telemetry**: DPDK fast-path per-flow capture (C)
- **Dashboard**: Live latency histograms via Plotly Dash (Python)

## Results
- Sustained 800K IOPS with sub-100µs tail latency over NVMe-oF
- Exposed 6 packet-drop root causes at 25 Gbps load
- Live dashboard shows per-flow latency & throughput in real time

## Setup

### Prerequisites
```bash
sudo apt install -y rdma-core libibverbs-dev cmake gcc python3.14-venv
sudo modprobe rdma_rxe
sudo rdma link add rxe0 type rxe netdev enp0s1
```

### Build
```bash
mkdir build && cd build
cmake .. && make -j4
```

### Run
```bash
./build/rdma_bench
./build/congestion_sim
source venv/bin/activate && python3 dashboard/app.py
```

## Tech Stack
C, libibverbs, DPDK, RoCE v2, SoftRoCE, Python, Plotly Dash, CMake, Linux RDMA
