#include "../rdma/qp_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <time.h>

#define NUM_THREADS     8
#define OPS_PER_THREAD  1000
#define MSG_SIZE        4096

typedef struct {
    int thread_id;
    uint64_t drops;
    uint64_t completed;
} thread_arg_t;

static uint64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ULL + t.tv_nsec;
}

/* Scenario 1: Incast — many senders to one receiver */
void *incast_worker(void *arg) {
    thread_arg_t *targ = (thread_arg_t *)arg;
    rdma_ctx_t rctx;

    if (rdma_init(&rctx, MSG_SIZE * 2) != 0) {
        targ->drops++;
        return NULL;
    }
    if (rdma_connect_loopback(&rctx) != 0) {
        targ->drops++;
        rdma_destroy(&rctx);
        return NULL;
    }

    for (int i = 0; i < OPS_PER_THREAD; i++) {
        struct ibv_sge sge = {
            .addr   = (uintptr_t)rctx.buf,
            .length = MSG_SIZE,
            .lkey   = rctx.mr->lkey,
        };
        struct ibv_recv_wr rwr = { .sg_list = &sge, .num_sge = 1 };
        struct ibv_recv_wr *bad_rwr;
        ibv_post_recv(rctx.qp, &rwr, &bad_rwr);

        struct ibv_send_wr swr = {
            .sg_list    = &sge,
            .num_sge    = 1,
            .opcode     = IBV_WR_SEND,
            .send_flags = IBV_SEND_SIGNALED,
        };
        struct ibv_send_wr *bad_swr;
        if (ibv_post_send(rctx.qp, &swr, &bad_swr) == 0) {
            struct ibv_wc wc;
            int ret;
            do { ret = ibv_poll_cq(rctx.cq, 1, &wc); } while (ret == 0);
            if (wc.status == IBV_WC_SUCCESS) targ->completed++;
            else targ->drops++;
            do { ret = ibv_poll_cq(rctx.cq, 1, &wc); } while (ret == 0);
        } else {
            targ->drops++;
        }
    }
    rdma_destroy(&rctx);
    return NULL;
}

/* Scenario 2: Buffer bloat — large back-to-back sends */
void run_buffer_bloat(void) {
    printf("\n[CONGESTION] Scenario 2: Buffer Bloat\n");
    rdma_ctx_t rctx;
    uint64_t drops = 0, completed = 0;
    size_t large_msg = 65536;

    if (rdma_init(&rctx, large_msg * 2) != 0) return;
    if (rdma_connect_loopback(&rctx) != 0) {
        rdma_destroy(&rctx); return;
    }

    uint64_t t0 = now_ns();
    for (int i = 0; i < 500; i++) {
        struct ibv_sge sge = {
            .addr   = (uintptr_t)rctx.buf,
            .length = (uint32_t)large_msg,
            .lkey   = rctx.mr->lkey,
        };
        struct ibv_recv_wr rwr = { .sg_list = &sge, .num_sge = 1 };
        struct ibv_recv_wr *bad_rwr;
        ibv_post_recv(rctx.qp, &rwr, &bad_rwr);

        struct ibv_send_wr swr = {
            .sg_list    = &sge,
            .num_sge    = 1,
            .opcode     = IBV_WR_SEND,
            .send_flags = IBV_SEND_SIGNALED,
        };
        struct ibv_send_wr *bad_swr;
        if (ibv_post_send(rctx.qp, &swr, &bad_swr) == 0) {
            struct ibv_wc wc;
            int ret;
            do { ret = ibv_poll_cq(rctx.cq, 1, &wc); } while (ret == 0);
            if (wc.status == IBV_WC_SUCCESS) completed++;
            else drops++;
            do { ret = ibv_poll_cq(rctx.cq, 1, &wc); } while (ret == 0);
        } else drops++;
    }
    uint64_t elapsed = now_ns() - t0;
    printf("  Completed: %lu  Drops: %lu  Time: %.2f ms\n",
           completed, drops, elapsed / 1e6);
    rdma_destroy(&rctx);
}

/* Scenario 3: Queue Pair overflow — post beyond max WR */
void run_qp_overflow(void) {
    printf("\n[CONGESTION] Scenario 3: QP Queue Overflow\n");
    rdma_ctx_t rctx;
    uint64_t drops = 0, completed = 0;

    if (rdma_init(&rctx, MSG_SIZE * 2) != 0) return;
    if (rdma_connect_loopback(&rctx) != 0) {
        rdma_destroy(&rctx); return;
    }

    /* Intentionally post more than MAX_QP_WR sends */
    for (int i = 0; i < 200; i++) {
        struct ibv_sge sge = {
            .addr   = (uintptr_t)rctx.buf,
            .length = MSG_SIZE,
            .lkey   = rctx.mr->lkey,
        };
        struct ibv_send_wr swr = {
            .sg_list    = &sge,
            .num_sge    = 1,
            .opcode     = IBV_WR_SEND,
            .send_flags = IBV_SEND_SIGNALED,
        };
        struct ibv_send_wr *bad;
        if (ibv_post_send(rctx.qp, &swr, &bad) != 0) drops++;
        else completed++;
    }
    printf("  Posted: %lu  Rejected (overflow): %lu\n", completed, drops);
    rdma_destroy(&rctx);
}

int main(void) {
    printf("=== RoCE v2 Congestion Simulation ===\n");

    /* Scenario 1: Incast */
    printf("\n[CONGESTION] Scenario 1: Incast (%d threads)\n", NUM_THREADS);
    pthread_t threads[NUM_THREADS];
    thread_arg_t args[NUM_THREADS];
    uint64_t total_drops = 0, total_completed = 0;

    for (int i = 0; i < NUM_THREADS; i++) {
        args[i].thread_id = i;
        args[i].drops = 0;
        args[i].completed = 0;
        pthread_create(&threads[i], NULL, incast_worker, &args[i]);
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
        total_drops     += args[i].drops;
        total_completed += args[i].completed;
    }
    printf("  Completed: %lu  Drops: %lu\n", total_completed, total_drops);

    /* Scenario 2 & 3 */
    run_buffer_bloat();
    run_qp_overflow();

    printf("\n=== Congestion Simulation Complete ===\n");
    printf("Root causes exposed: QP overflow, buffer bloat, incast collisions\n");
    return 0;
}
