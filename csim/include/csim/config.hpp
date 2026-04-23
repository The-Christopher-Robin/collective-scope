#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace csim {

enum class CollectiveOp {
    AllReduce,
    AllGather,
    ReduceScatter,
};

enum class CollectiveAlgo {
    Ring,
    Tree,
};

struct LinkOverride {
    std::size_t src;
    std::size_t dst;
    double bandwidth_gbps;  // override link bandwidth for a single directed edge
};

struct RankOverride {
    std::size_t rank;
    double compute_delay_us;  // extra per-step compute delay (straggler injection)
};

struct HostKnobs {
    int numa_pin = 1;        // 0 = none, 1 = near NIC
    int cpu_affinity = 1;    // 0 = none, 1 = pinned, 2 = pinned + isolated cores
    int qp_batch = 8;        // outstanding QPs batched per send
    int zero_copy = 1;       // 0 = bounce buffer, 1 = zero copy
};

struct DcqcnKnobs {
    double kmin_bytes = 32.0 * 1024.0;    // ECN min threshold
    double kmax_bytes = 120.0 * 1024.0;   // ECN max threshold
    double pmax = 0.01;                    // ECN marking probability at kmax
    double alpha_init = 0.5;               // DCQCN alpha init
    double g = 1.0 / 256.0;                // EWMA gain
    double rate_ai_gbps = 5.0;             // additive increase
    double pfc_threshold_bytes = 200.0 * 1024.0;  // PFC pause trigger
    double pfc_resume_bytes = 80.0 * 1024.0;
};

struct SimConfig {
    // topology
    std::size_t num_ranks = 8;
    double link_bandwidth_gbps = 100.0;
    double link_base_latency_us = 2.0;
    double link_queue_depth_bytes = 1.0 * 1024.0 * 1024.0;

    // payload
    std::size_t message_bytes = 64 * 1024 * 1024;  // per rank
    std::size_t chunk_bytes = 4 * 1024;            // MTU-ish chunk

    // op + algo
    CollectiveOp op = CollectiveOp::AllReduce;
    CollectiveAlgo algo = CollectiveAlgo::Ring;
    int num_iterations = 20;

    // host-network knobs
    HostKnobs host;

    // congestion knobs
    DcqcnKnobs dcqcn;

    // fault injection
    std::vector<LinkOverride> slow_links;
    std::vector<RankOverride> stragglers;
    bool incast_phase = false;   // reduce-to-root incast stage

    // output
    int trace_sample_every_us = 0;   // 0 = emit every event
    std::uint64_t seed = 42;
};

// Parse SimConfig from a minimal JSON object on an input stream. Throws on malformed input.
SimConfig parse_config(std::istream& in);

// Write the canonical form of a config as a header line for trace reproducibility.
void write_header(std::ostream& out, const SimConfig& cfg);

}  // namespace csim
