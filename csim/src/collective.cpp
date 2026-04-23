#include "csim/collective.hpp"

#include "csim/congestion.hpp"

#include <algorithm>
#include <cmath>

namespace csim {

namespace {

double host_overhead_us(const HostKnobs& h) {
    // Rough model: each knob trims a few hundred nanoseconds of host overhead.
    // These numbers are order-of-magnitude, not production-calibrated.
    double us = 2.5;
    if (h.numa_pin == 0) us += 0.8;
    if (h.cpu_affinity == 0) us += 0.6;
    if (h.zero_copy == 0) us += 0.5;
    // QP batching amortizes CQ polling over more WQEs.
    const double batch = std::max(1, h.qp_batch);
    us += 1.2 / batch;
    return us;
}

}  // namespace

CollectiveRunner::CollectiveRunner(SimConfig cfg, Fabric& fabric, Tracer& tracer)
    : cfg_(std::move(cfg)), fabric_(fabric), tracer_(tracer), rng_(cfg_.seed) {}

double CollectiveRunner::straggler_delay_us(std::size_t rank) const {
    for (const auto& s : cfg_.stragglers) {
        if (s.rank == rank) return s.compute_delay_us;
    }
    return 0.0;
}

double CollectiveRunner::transmit_chunk(std::size_t src, std::size_t dst,
                                        double t_start_us, std::size_t bytes,
                                        std::vector<RankStats>& stats) {
    auto& link = fabric_.link(src, dst);
    auto& qp = fabric_.qp(src, dst);

    const double bits = static_cast<double>(bytes) * 8.0;
    const double service_us = (bits / (link.bandwidth_gbps * 1.0e9)) * 1.0e6;
    // Sender-side gap induced by any DCQCN rate reduction on this QP. If the
    // QP rate equals the link rate there is no extra gap.
    double sender_gap_us = 0.0;
    if (qp.rate_gbps < link.bandwidth_gbps) {
        const double inject_us = (bits / (qp.rate_gbps * 1.0e9)) * 1.0e6;
        sender_gap_us = std::max(0.0, inject_us - service_us);
    }

    const double arrive_t = t_start_us + link.base_latency_us + sender_gap_us;
    const double service_start = std::max(arrive_t, link.busy_until_us);
    const double service_finish = service_start + service_us;

    // Bytes already queued on egress when this packet arrives. For a solo
    // flow per link this is zero; it grows only when multiple flows share the
    // same egress (incast, collapsed hash buckets).
    const double backlog_time_us = std::max(0.0, link.busy_until_us - arrive_t);
    const double queue_bytes = std::min(
        link.queue_depth_bytes,
        backlog_time_us * link.bandwidth_gbps * 1.0e9 / 8.0e6
            + static_cast<double>(bytes));

    bool marked = ecn_should_mark(queue_bytes, cfg_.dcqcn, rng_);
    double pfc_us = 0.0;
    if (pfc_should_pause(queue_bytes, cfg_.dcqcn)) {
        pfc_us = service_us * 0.5;
        link.paused = true;
        link.pfc_pauses_emitted++;
        qp.pfc_pauses_received++;
        stats[src].pfc_pauses++;
        tracer_.pfc_pause(t_start_us, src, dst, queue_bytes, pfc_us);
    } else if (link.paused && pfc_should_resume(queue_bytes, cfg_.dcqcn)) {
        link.paused = false;
    }

    const double host_us = host_overhead_us(cfg_.host);
    const double arrive_us = service_finish + pfc_us + host_us;

    link.busy_until_us = service_finish + pfc_us;

    if (marked) {
        link.ecn_marked_packets++;
        qp.packets_ecn_marked++;
        stats[src].ecn_marked++;
        tracer_.ecn_mark(arrive_t, src, dst, queue_bytes);
        // CNP feedback echoes back after roughly half-RTT of base latency.
        dcqcn_on_cnp(qp, arrive_us + link.base_latency_us,
                     link.bandwidth_gbps, cfg_.dcqcn);
        tracer_.cnp_delivered(arrive_us + link.base_latency_us, src, dst,
                              qp.rate_gbps);
    } else {
        dcqcn_periodic_ai(qp, arrive_us, link.bandwidth_gbps, cfg_.dcqcn);
    }

    qp.packets_sent++;
    stats[src].packets_sent++;
    stats[src].step_latency.record(arrive_us - t_start_us);
    stats[src].total_us += (arrive_us - t_start_us);

    return arrive_us;
}

double CollectiveRunner::ring_step(int iter, int step, double step_begin_us,
                                   std::size_t chunk_bytes,
                                   std::vector<RankStats>& stats) {
    const auto n = fabric_.num_ranks();
    const std::size_t packet = std::min<std::size_t>(cfg_.chunk_bytes,
                                                      chunk_bytes);
    const std::size_t num_packets =
        std::max<std::size_t>(1, (chunk_bytes + packet - 1) / packet);

    tracer_.step_begin(step_begin_us, iter, step, "ring");
    double step_end = step_begin_us;

    for (std::size_t r = 0; r < n; ++r) {
        const std::size_t dst = (r + 1) % n;
        double cursor = step_begin_us + straggler_delay_us(r);
        for (std::size_t k = 0; k < num_packets; ++k) {
            cursor = transmit_chunk(r, dst, cursor, packet, stats);
        }
        if (cursor > step_end) step_end = cursor;
    }

    tracer_.step_end(step_end, iter, step, "ring", step_end - step_begin_us);
    return step_end - step_begin_us;
}

double CollectiveRunner::tree_step(int iter, int step, double step_begin_us,
                                   std::size_t chunk_bytes,
                                   std::vector<RankStats>& stats) {
    // Binomial-tree reduce: at step k, ranks with bit k unset receive from the
    // peer with bit k set. Not full fidelity but captures log2(N) behavior.
    const auto n = fabric_.num_ranks();
    tracer_.step_begin(step_begin_us, iter, step, "tree");
    double step_end = step_begin_us;
    const std::size_t mask = (std::size_t{1} << step);
    const std::size_t packet = std::min<std::size_t>(cfg_.chunk_bytes, chunk_bytes);
    const std::size_t num_packets =
        std::max<std::size_t>(1, (chunk_bytes + packet - 1) / packet);
    for (std::size_t r = 0; r < n; ++r) {
        if ((r & mask) != 0) {
            const std::size_t dst = r ^ mask;
            double cursor = step_begin_us + straggler_delay_us(r);
            for (std::size_t k = 0; k < num_packets; ++k) {
                cursor = transmit_chunk(r, dst, cursor, packet, stats);
            }
            if (cursor > step_end) step_end = cursor;
        }
    }
    tracer_.step_end(step_end, iter, step, "tree", step_end - step_begin_us);
    return step_end - step_begin_us;
}

double CollectiveRunner::incast_to_root(int iter, double step_begin_us,
                                        std::size_t chunk_bytes,
                                        std::vector<RankStats>& stats) {
    const auto n = fabric_.num_ranks();
    const int incast_step = static_cast<int>(2 * (n - 1));
    tracer_.step_begin(step_begin_us, iter, incast_step, "incast");
    double step_end = step_begin_us;
    const std::size_t packet = std::min<std::size_t>(cfg_.chunk_bytes, chunk_bytes);
    const std::size_t num_packets =
        std::max<std::size_t>(1, (chunk_bytes + packet - 1) / packet);
    // All non-root ranks pile onto the root's ingress link at once.
    for (std::size_t r = 1; r < n; ++r) {
        double cursor = step_begin_us;
        for (std::size_t k = 0; k < num_packets; ++k) {
            cursor = transmit_chunk(r, 0, cursor, packet, stats);
        }
        if (cursor > step_end) step_end = cursor;
    }
    tracer_.step_end(step_end, iter, incast_step, "incast",
                     step_end - step_begin_us);
    return step_end - step_begin_us;
}

CollectiveResult CollectiveRunner::run() {
    const auto n = fabric_.num_ranks();
    CollectiveResult result;
    result.per_rank.resize(n);
    for (std::size_t r = 0; r < n; ++r) result.per_rank[r].rank = r;

    const std::size_t chunk = std::max<std::size_t>(1, cfg_.message_bytes / n);

    double now_us = 0.0;
    for (int iter = 0; iter < cfg_.num_iterations; ++iter) {
        const double iter_start = now_us;

        if (cfg_.algo == CollectiveAlgo::Ring) {
            const int steps = 2 * static_cast<int>(n - 1);
            for (int s = 0; s < steps; ++s) {
                const double dur = ring_step(iter, s, now_us, chunk,
                                             result.per_rank);
                now_us += dur;
            }
        } else {
            const int max_step = static_cast<int>(
                std::ceil(std::log2(static_cast<double>(n))));
            for (int s = 0; s < max_step; ++s) {
                const double dur = tree_step(iter, s, now_us, chunk,
                                             result.per_rank);
                now_us += dur;
            }
        }

        if (cfg_.incast_phase) {
            const double dur = incast_to_root(iter, now_us, chunk, result.per_rank);
            now_us += dur;
        }

        const double iter_us = now_us - iter_start;
        tracer_.collective_complete(now_us, iter, iter_us);
        result.iter_latency_us.push_back(iter_us);
    }

    // bus bandwidth: standard ring all-reduce expression 2*(N-1)/N * S / T
    if (!result.iter_latency_us.empty()) {
        double sum = 0.0;
        for (double v : result.iter_latency_us) sum += v;
        const double mean_us = sum / static_cast<double>(result.iter_latency_us.size());
        const double factor = 2.0 * static_cast<double>(n - 1) / static_cast<double>(n);
        const double bytes = factor * static_cast<double>(cfg_.message_bytes);
        const double bits = bytes * 8.0;
        const double seconds = mean_us / 1.0e6;
        if (seconds > 0.0) {
            result.bus_bandwidth_gbps = (bits / 1.0e9) / seconds;
        }
    }

    for (std::size_t r = 0; r < n; ++r) {
        auto& rs = result.per_rank[r];
        tracer_.rank_summary(r, rs.ecn_marked, rs.pfc_pauses,
                             rs.step_latency.percentile(50.0),
                             rs.step_latency.percentile(95.0),
                             rs.step_latency.percentile(99.0));
    }

    return result;
}

}  // namespace csim
