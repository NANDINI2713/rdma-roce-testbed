#ifndef QP_MANAGER_H
#define QP_MANAGER_H

#include <infiniband/verbs.h>
#include <stdint.h>

#define MAX_QP_WR    128
#define MAX_CQ_SIZE  256
#define GID_INDEX    0
#define IB_PORT      1

typedef struct {
    struct ibv_context   *ctx;
    struct ibv_pd        *pd;
    struct ibv_cq        *cq;
    struct ibv_qp        *qp;
    struct ibv_mr        *mr;
    void                 *buf;
    size_t                buf_size;
    uint32_t              qp_num;
    union  ibv_gid        gid;
} rdma_ctx_t;

int  rdma_init(rdma_ctx_t *rctx, size_t buf_size);
int  rdma_connect_loopback(rdma_ctx_t *rctx);
void rdma_destroy(rdma_ctx_t *rctx);

#endif
