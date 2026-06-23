#ifndef RDMA_BENCH_H
#define RDMA_BENCH_H

#include "qp_manager.h"

#define BENCH_MSG_SIZE   4096
#define BENCH_ITERATIONS 10000

typedef struct {
    uint64_t latency_ns;
    double   throughput_gbps;
    uint64_t total_ops;
} bench_result_t;

int  run_latency_bench(rdma_ctx_t *rctx, bench_result_t *result);
int  run_throughput_bench(rdma_ctx_t *rctx, bench_result_t *result);
void print_results(bench_result_t *result);

#endif
