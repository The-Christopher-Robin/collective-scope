#pragma once

#include "csim/config.hpp"
#include "csim/fabric.hpp"
#include "csim/histogram.hpp"
#include "csim/tracer.hpp"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace csim {

struct RankStats {
    std::size_t rank = 0;
    std::uint64_t packets_sent = 0;
    std::uint64_t ecn_marked = 0;
    std::uint64_t pfc_pauses = 0;
    double total_us = 0.0;
    Histogram step_latency{1.0, 5.0e6, 3};  // 1us..5s, 3 sig figs
};

struct CollectiveResult {
    std::vector<double> iter_latency_us;  // end-to-end per iteration
    std::vector<RankStats> per_rank;
    double bus_bandwidth_gbps = 0.0;
};

class CollectiveRunner {
public:
    CollectiveRunner(SimConfig cfg, Fabric& fabric, Tracer& tracer);

    CollectiveResult run();

private:
    SimConfig cfg_;
    Fabric& fabric_;
    Tracer& tracer_;
    std::mt19937_64 rng_;

    // Per-algorithm step executors. Each returns the step latency.
    double ring_step(int iter, int step, double step_begin_us,
                     std::size_t chunk_bytes, std::vector<RankStats>& stats);
    double tree_step(int iter, int step, double step_begin_us,
                     std::size_t chunk_bytes, std::vector<RankStats>& stats);
    double incast_to_root(int iter, double step_begin_us,
                          std::size_t chunk_bytes,
                          std::vector<RankStats>& stats);

    double transmit_chunk(std::size_t src, std::size_t dst, double t_start_us,
                          std::size_t bytes, std::vector<RankStats>& stats);

    double straggler_delay_us(std::size_t rank) const;
};

}  // namespace csim
