#include "csim/congestion.hpp"

#include <algorithm>
#include <cmath>

namespace csim {

bool ecn_should_mark(double queue_bytes, const DcqcnKnobs& k, std::mt19937_64& rng) {
    if (queue_bytes <= k.kmin_bytes) return false;
    if (queue_bytes >= k.kmax_bytes) return true;
    const double frac = (queue_bytes - k.kmin_bytes) / (k.kmax_bytes - k.kmin_bytes);
    const double p = frac * k.pmax;
    std::uniform_real_distribution<double> d(0.0, 1.0);
    return d(rng) < p;
}

bool pfc_should_pause(double queue_bytes, const DcqcnKnobs& k) {
    return queue_bytes >= k.pfc_threshold_bytes;
}

bool pfc_should_resume(double queue_bytes, const DcqcnKnobs& k) {
    return queue_bytes <= k.pfc_resume_bytes;
}

void dcqcn_on_cnp(QpState& qp, double now_us, double /*max_rate_gbps*/,
                  const DcqcnKnobs& k) {
    // EWMA of marking probability -> alpha
    qp.alpha = (1.0 - k.g) * qp.alpha + k.g * 1.0;
    const double factor = 1.0 - qp.alpha / 2.0;
    qp.rate_gbps = std::max(1.0, qp.rate_gbps * std::max(0.1, factor));
    qp.last_cnp_us = now_us;
    qp.last_ai_us = now_us;
}

void dcqcn_periodic_ai(QpState& qp, double now_us, double max_rate_gbps,
                       const DcqcnKnobs& k) {
    // Add one AI step every ~55us (RP_Timer) if no CNP in a while.
    constexpr double kRpTimerUs = 55.0;
    if (now_us - qp.last_ai_us < kRpTimerUs) return;
    if (now_us - qp.last_cnp_us < kRpTimerUs && qp.last_cnp_us >= 0.0) return;

    qp.alpha *= (1.0 - k.g);
    qp.rate_gbps = std::min(max_rate_gbps, qp.rate_gbps + k.rate_ai_gbps);
    qp.last_ai_us = now_us;
}

}  // namespace csim
