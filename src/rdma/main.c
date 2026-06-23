#include "qp_manager.h"
#include "rdma_bench.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    rdma_ctx_t    rctx;
    bench_result_t lat_result = {0};
    bench_result_t tput_result = {0};

    printf("=== RDMA/RoCE Testbed Starting ===\n");

    if (rdma_init(&rctx, BENCH_MSG_SIZE * 2) != 0) {
        fprintf(stderr, "RDMA init failed\n"); return 1;
    }
    if (rdma_connect_loopback(&rctx) != 0) {
        fprintf(stderr, "RDMA connect failed\n"); return 1;
    }

    run_latency_bench(&rctx, &lat_result);
    print_results(&lat_result);

    run_throughput_bench(&rctx, &tput_result);
    print_results(&tput_result);

    rdma_destroy(&rctx);
    return 0;
}
