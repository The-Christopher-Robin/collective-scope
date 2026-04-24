#include "csim/congestion.hpp"

#include <cassert>
#include <cstdio>

int main() {
    csim::DcqcnKnobs k;
    std::mt19937_64 rng(7);

    // Below kmin: never mark.
    for (int i = 0; i < 1000; ++i) {
        assert(!csim::ecn_should_mark(k.kmin_bytes * 0.5, k, rng));
    }

    // At kmax: always mark.
    for (int i = 0; i < 50; ++i) {
        assert(csim::ecn_should_mark(k.kmax_bytes * 1.5, k, rng));
    }

    // PFC trip points.
    assert(!csim::pfc_should_pause(k.pfc_threshold_bytes * 0.5, k));
    assert(csim::pfc_should_pause(k.pfc_threshold_bytes * 1.1, k));
    assert(csim::pfc_should_resume(k.pfc_resume_bytes * 0.5, k));

    // DCQCN reactions reduce rate.
    csim::QpState qp;
    qp.rate_gbps = 100.0;
    qp.alpha = 0.5;
    const double r0 = qp.rate_gbps;
    csim::dcqcn_on_cnp(qp, 10.0, 100.0, k);
    assert(qp.rate_gbps < r0);
    assert(qp.rate_gbps >= 1.0);

    // Periodic AI should eventually recover rate toward max.
    const double r1 = qp.rate_gbps;
    for (int i = 0; i < 200; ++i) {
        csim::dcqcn_periodic_ai(qp, 100.0 + i * 60.0, 100.0, k);
    }
    assert(qp.rate_gbps > r1);

    std::printf("OK congestion rate_final=%.2f\n", qp.rate_gbps);
    return 0;
}
