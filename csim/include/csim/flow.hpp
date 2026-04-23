#pragma once

#include <cstddef>
#include <cstdint>

namespace csim {

// Simplified queue-pair state. Tracks sender rate, in-flight bytes, and
// receiver-side ECN counters so DCQCN can react to feedback.
struct QpState {
    std::size_t src = 0;
    std::size_t dst = 0;
    double rate_gbps = 100.0;
    double alpha = 0.5;
    double inflight_bytes = 0.0;

    std::uint64_t packets_sent = 0;
    std::uint64_t packets_ecn_marked = 0;
    std::uint64_t pfc_pauses_received = 0;

    // last time the sender got a congestion notification packet
    double last_cnp_us = -1.0;

    // additive-increase timer
    double last_ai_us = 0.0;
};

}  // namespace csim
