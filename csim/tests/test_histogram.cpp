#include "csim/histogram.hpp"

#include <cassert>
#include <cstdio>
#include <cmath>

int main() {
    csim::Histogram h(1.0, 1.0e6, 3);

    for (int i = 1; i <= 10000; ++i) {
        h.record(static_cast<double>(i));
    }

    assert(h.count() == 10000);

    const double p50 = h.percentile(50.0);
    const double p99 = h.percentile(99.0);
    const double p999 = h.percentile(99.9);

    // p50 should land near 5000, p99 near 9900. Allow generous slack because
    // we use log-spaced buckets.
    assert(p50 > 3000.0 && p50 < 7000.0);
    assert(p99 > 8000.0 && p99 < 11000.0);
    assert(p999 > p99);

    // Edge cases.
    csim::Histogram empty(1.0, 1000.0, 2);
    assert(empty.percentile(50.0) == 0.0);

    std::printf("OK histogram p50=%.1f p99=%.1f p999=%.1f\n", p50, p99, p999);
    return 0;
}
