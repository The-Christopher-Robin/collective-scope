#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace csim {

// Fixed-range logarithmic histogram for microsecond latency buckets.
// Not a full HdrHistogram implementation, but tracks the same p50/p95/p99 tail
// semantics with bounded memory.
class Histogram {
public:
    Histogram(double min_us, double max_us, int significant_figures);

    void record(double value_us);

    std::uint64_t count() const { return count_; }
    double min() const { return min_recorded_; }
    double max() const { return max_recorded_; }
    double mean() const;
    double percentile(double p) const;  // p in [0, 100]

    std::size_t bucket_count() const { return buckets_.size(); }

private:
    double min_us_;
    double max_us_;
    double log_min_;
    double log_max_;
    std::vector<std::uint64_t> buckets_;
    std::uint64_t count_ = 0;
    double sum_us_ = 0.0;
    double min_recorded_ = 0.0;
    double max_recorded_ = 0.0;

    std::size_t bucket_for(double value_us) const;
    double lower_edge(std::size_t idx) const;
    double upper_edge(std::size_t idx) const;
};

}  // namespace csim
