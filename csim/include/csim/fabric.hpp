#pragma once

#include "csim/config.hpp"
#include "csim/flow.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace csim {

// One directed link in the fabric (src -> dst).
struct Link {
    std::size_t src;
    std::size_t dst;
    double bandwidth_gbps;
    double base_latency_us;
    double queue_depth_bytes;

    // Time (us) the last packet on this link will finish serializing. New
    // arrivals queue behind this: start = max(now, busy_until).
    double busy_until_us = 0.0;

    bool paused = false;
    std::uint64_t ecn_marked_packets = 0;
    std::uint64_t pfc_pauses_emitted = 0;
    double paused_for_us = 0.0;
};

// Full-mesh directed link graph between num_ranks ranks. This is NOT a real
// physical topology, it is the logical per-destination link model that RoCE
// flows see after Clos-fabric hashing collapses them.
class Fabric {
public:
    Fabric(const SimConfig& cfg);

    std::size_t num_ranks() const { return num_ranks_; }

    Link& link(std::size_t src, std::size_t dst);
    const Link& link(std::size_t src, std::size_t dst) const;

    QpState& qp(std::size_t src, std::size_t dst);

    // Compute serialization time for a chunk on a link in microseconds.
    double serialization_us(const Link& l, double bytes) const;

private:
    std::size_t num_ranks_;
    std::vector<Link> links_;
    std::vector<QpState> qps_;

    std::size_t idx(std::size_t src, std::size_t dst) const {
        return src * num_ranks_ + dst;
    }
};

}  // namespace csim
