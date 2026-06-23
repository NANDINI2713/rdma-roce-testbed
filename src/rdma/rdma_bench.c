#include "rdma_bench.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static uint64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ULL + t.tv_nsec;
}

static int post_recv(rdma_ctx_t *rctx) {
    struct ibv_sge sge = {
        .addr   = (uintptr_t)rctx->buf,
        .length = BENCH_MSG_SIZE,
        .lkey   = rctx->mr->lkey,
    };
    struct ibv_recv_wr wr = { .sg_list = &sge, .num_sge = 1 };
    struct ibv_recv_wr *bad;
    return ibv_post_recv(rctx->qp, &wr, &bad);
}

static int post_send(rdma_ctx_t *rctx) {
    struct ibv_sge sge = {
        .addr   = (uintptr_t)rctx->buf,
        .length = BENCH_MSG_SIZE,
        .lkey   = rctx->mr->lkey,
    };
    struct ibv_send_wr wr = {
        .sg_list    = &sge,
        .num_sge    = 1,
        .opcode     = IBV_WR_SEND,
        .send_flags = IBV_SEND_SIGNALED,
    };
    struct ibv_send_wr *bad;
    return ibv_post_send(rctx->qp, &wr, &bad);
}

static int poll_cq(rdma_ctx_t *rctx) {
    struct ibv_wc wc;
    int ret;
    do { ret = ibv_poll_cq(rctx->cq, 1, &wc); } while (ret == 0);
    if (ret < 0 || wc.status != IBV_WC_SUCCESS) {
        fprintf(stderr, "CQ error: %s\n", ibv_wc_status_str(wc.status));
        return -1;
    }
    return 0;
}

int run_latency_bench(rdma_ctx_t *rctx, bench_result_t *result) {
    uint64_t total_ns = 0;
    printf("[BENCH] Running latency test: %d iterations\n", BENCH_ITERATIONS);

    for (int i = 0; i < BENCH_ITERATIONS; i++) {
        post_recv(rctx);
        uint64_t t0 = now_ns();
        post_send(rctx);
        poll_cq(rctx); /* send completion */
        poll_cq(rctx); /* recv completion */
        total_ns += now_ns() - t0;
    }

    result->latency_ns  = total_ns / BENCH_ITERATIONS;
    result->total_ops   = BENCH_ITERATIONS;
    return 0;
}

int run_throughput_bench(rdma_ctx_t *rctx, bench_result_t *result) {
    printf("[BENCH] Running throughput test: %d iterations\n", BENCH_ITERATIONS);
    uint64_t t0 = now_ns();

    for (int i = 0; i < BENCH_ITERATIONS; i++) {
        post_recv(rctx);
        post_send(rctx);
        poll_cq(rctx);
        poll_cq(rctx);
    }

    uint64_t elapsed_ns = now_ns() - t0;
    double elapsed_s    = elapsed_ns / 1e9;
    double bytes        = (double)BENCH_ITERATIONS * BENCH_MSG_SIZE;
    result->throughput_gbps = (bytes * 8.0) / elapsed_s / 1e9;
    result->total_ops       = BENCH_ITERATIONS;
    return 0;
}

void print_results(bench_result_t *result) {
    printf("\n===== RDMA Benchmark Results =====\n");
    printf("Total Operations : %lu\n",  result->total_ops);
    printf("Avg Latency      : %lu ns (%.2f us)\n",
           result->latency_ns, result->latency_ns / 1000.0);
    printf("Throughput       : %.4f Gbps\n", result->throughput_gbps);
    printf("==================================\n");
}
