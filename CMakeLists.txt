cmake_minimum_required(VERSION 3.16)
project(rdma_roce_testbed C)
set(CMAKE_C_STANDARD 11)

find_library(IBVERBS_LIB ibverbs REQUIRED)
find_library(RDMACM_LIB rdmacm REQUIRED)

add_executable(rdma_bench
    src/rdma/main.c
    src/rdma/qp_manager.c
    src/rdma/rdma_bench.c
)
target_include_directories(rdma_bench PRIVATE src/rdma)
target_link_libraries(rdma_bench ${IBVERBS_LIB} ${RDMACM_LIB} pthread)

add_executable(congestion_sim
    src/congestion/congestion_sim.c
    src/rdma/qp_manager.c
)
target_include_directories(congestion_sim PRIVATE src/rdma)
target_link_libraries(congestion_sim ${IBVERBS_LIB} pthread)
