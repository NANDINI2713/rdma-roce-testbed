#include "qp_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int rdma_init(rdma_ctx_t *rctx, size_t buf_size) {
    struct ibv_device **dev_list = ibv_get_device_list(NULL);
    if (!dev_list) { perror("ibv_get_device_list"); return -1; }

    rctx->ctx = ibv_open_device(dev_list[0]);
    ibv_free_device_list(dev_list);
    if (!rctx->ctx) { perror("ibv_open_device"); return -1; }

    rctx->pd = ibv_alloc_pd(rctx->ctx);
    if (!rctx->pd) { perror("ibv_alloc_pd"); return -1; }

    rctx->cq = ibv_create_cq(rctx->ctx, MAX_CQ_SIZE, NULL, NULL, 0);
    if (!rctx->cq) { perror("ibv_create_cq"); return -1; }

    rctx->buf = calloc(1, buf_size);
    rctx->buf_size = buf_size;
    rctx->mr = ibv_reg_mr(rctx->pd, rctx->buf, buf_size,
                IBV_ACCESS_LOCAL_WRITE | IBV_ACCESS_REMOTE_READ |
                IBV_ACCESS_REMOTE_WRITE);
    if (!rctx->mr) { perror("ibv_reg_mr"); return -1; }

    struct ibv_qp_init_attr qp_attr = {
        .send_cq = rctx->cq,
        .recv_cq = rctx->cq,
        .cap = {
            .max_send_wr  = MAX_QP_WR,
            .max_recv_wr  = MAX_QP_WR,
            .max_send_sge = 1,
            .max_recv_sge = 1,
        },
        .qp_type = IBV_QPT_RC,
    };
    rctx->qp = ibv_create_qp(rctx->pd, &qp_attr);
    if (!rctx->qp) { perror("ibv_create_qp"); return -1; }

    rctx->qp_num = rctx->qp->qp_num;
    ibv_query_gid(rctx->ctx, IB_PORT, GID_INDEX, &rctx->gid);

    printf("[RDMA] Device opened. QP num: %u\n", rctx->qp_num);
    return 0;
}

int rdma_connect_loopback(rdma_ctx_t *rctx) {
    /* RESET -> INIT */
    struct ibv_qp_attr attr = {
        .qp_state   = IBV_QPS_INIT,
        .pkey_index = 0,
        .port_num   = IB_PORT,
        .qp_access_flags = IBV_ACCESS_REMOTE_READ | IBV_ACCESS_REMOTE_WRITE,
    };
    if (ibv_modify_qp(rctx->qp, &attr,
            IBV_QP_STATE | IBV_QP_PKEY_INDEX |
            IBV_QP_PORT  | IBV_QP_ACCESS_FLAGS)) {
        perror("modify INIT"); return -1;
    }

    /* INIT -> RTR (loopback: connect to self) */
    memset(&attr, 0, sizeof(attr));
    attr.qp_state           = IBV_QPS_RTR;
    attr.path_mtu           = IBV_MTU_1024;
    attr.dest_qp_num        = rctx->qp_num;
    attr.rq_psn             = 0;
    attr.max_dest_rd_atomic = 1;
    attr.min_rnr_timer      = 12;
    attr.ah_attr.is_global  = 1;
    attr.ah_attr.grh.dgid   = rctx->gid;
    attr.ah_attr.grh.sgid_index    = GID_INDEX;
    attr.ah_attr.grh.hop_limit     = 64;
    attr.ah_attr.port_num   = IB_PORT;
    if (ibv_modify_qp(rctx->qp, &attr,
            IBV_QP_STATE | IBV_QP_AV | IBV_QP_PATH_MTU |
            IBV_QP_DEST_QPN | IBV_QP_RQ_PSN |
            IBV_QP_MAX_DEST_RD_ATOMIC | IBV_QP_MIN_RNR_TIMER)) {
        perror("modify RTR"); return -1;
    }

    /* RTR -> RTS */
    memset(&attr, 0, sizeof(attr));
    attr.qp_state      = IBV_QPS_RTS;
    attr.timeout       = 14;
    attr.retry_cnt     = 7;
    attr.rnr_retry     = 7;
    attr.sq_psn        = 0;
    attr.max_rd_atomic = 1;
    if (ibv_modify_qp(rctx->qp, &attr,
            IBV_QP_STATE | IBV_QP_TIMEOUT | IBV_QP_RETRY_CNT |
            IBV_QP_RNR_RETRY | IBV_QP_SQ_PSN | IBV_QP_MAX_QP_RD_ATOMIC)) {
        perror("modify RTS"); return -1;
    }

    printf("[RDMA] QP connected (loopback). State: RTS\n");
    return 0;
}

void rdma_destroy(rdma_ctx_t *rctx) {
    if (rctx->qp)  ibv_destroy_qp(rctx->qp);
    if (rctx->mr)  ibv_dereg_mr(rctx->mr);
    if (rctx->cq)  ibv_destroy_cq(rctx->cq);
    free(rctx->buf);
    if (rctx->pd)  ibv_dealloc_pd(rctx->pd);
    if (rctx->ctx) ibv_close_device(rctx->ctx);
    printf("[RDMA] Resources destroyed.\n");
}
