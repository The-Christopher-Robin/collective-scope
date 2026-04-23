#include "csim/fabric.hpp"

#include <stdexcept>

namespace csim {

Fabric::Fabric(const SimConfig& cfg) : num_ranks_(cfg.num_ranks) {
    links_.reserve(num_ranks_ * num_ranks_);
    qps_.reserve(num_ranks_ * num_ranks_);
    for (std::size_t s = 0; s < num_ranks_; ++s) {
        for (std::size_t d = 0; d < num_ranks_; ++d) {
            Link l{};
            l.src = s;
            l.dst = d;
            l.bandwidth_gbps = cfg.link_bandwidth_gbps;
            l.base_latency_us = cfg.link_base_latency_us;
            l.queue_depth_bytes = cfg.link_queue_depth_bytes;
            links_.push_back(l);

            QpState q{};
            q.src = s;
            q.dst = d;
            q.rate_gbps = cfg.link_bandwidth_gbps;
            q.alpha = cfg.dcqcn.alpha_init;
            qps_.push_back(q);
        }
    }

    for (const auto& o : cfg.slow_links) {
        if (o.src < num_ranks_ && o.dst < num_ranks_) {
            links_[idx(o.src, o.dst)].bandwidth_gbps = o.bandwidth_gbps;
            qps_[idx(o.src, o.dst)].rate_gbps = o.bandwidth_gbps;
        }
    }
}

Link& Fabric::link(std::size_t src, std::size_t dst) {
    if (src >= num_ranks_ || dst >= num_ranks_) {
        throw std::out_of_range("link index out of range");
    }
    return links_[idx(src, dst)];
}

const Link& Fabric::link(std::size_t src, std::size_t dst) const {
    if (src >= num_ranks_ || dst >= num_ranks_) {
        throw std::out_of_range("link index out of range");
    }
    return links_[idx(src, dst)];
}

QpState& Fabric::qp(std::size_t src, std::size_t dst) {
    return qps_[idx(src, dst)];
}

double Fabric::serialization_us(const Link& l, double bytes) const {
    const double bits = bytes * 8.0;
    const double gbits_per_us = l.bandwidth_gbps / 1.0e3;  // Gb/s -> Gb/us
    if (gbits_per_us <= 0.0) return 0.0;
    return (bits / 1.0e9) / gbits_per_us * 1.0e6;  // us
}

}  // namespace csim
