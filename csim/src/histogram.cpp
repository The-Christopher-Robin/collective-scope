#include "csim/histogram.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace csim {

Histogram::Histogram(double min_us, double max_us, int significant_figures)
    : min_us_(min_us), max_us_(max_us) {
    if (min_us <= 0.0 || max_us <= min_us) {
        throw std::invalid_argument("invalid histogram bounds");
    }
    log_min_ = std::log(min_us_);
    log_max_ = std::log(max_us_);
    const int n = std::max(16, significant_figures * 256);
    buckets_.assign(static_cast<std::size_t>(n), 0);
}

std::size_t Histogram::bucket_for(double value_us) const {
    if (value_us <= min_us_) return 0;
    if (value_us >= max_us_) return buckets_.size() - 1;
    const double lv = std::log(value_us);
    const double frac = (lv - log_min_) / (log_max_ - log_min_);
    auto idx = static_cast<std::size_t>(frac * static_cast<double>(buckets_.size()));
    if (idx >= buckets_.size()) idx = buckets_.size() - 1;
    return idx;
}

double Histogram::lower_edge(std::size_t idx) const {
    const double frac = static_cast<double>(idx) / static_cast<double>(buckets_.size());
    return std::exp(log_min_ + frac * (log_max_ - log_min_));
}

double Histogram::upper_edge(std::size_t idx) const {
    return lower_edge(idx + 1);
}

void Histogram::record(double value_us) {
    if (value_us < 0.0) return;
    if (count_ == 0) {
        min_recorded_ = value_us;
        max_recorded_ = value_us;
    } else {
        if (value_us < min_recorded_) min_recorded_ = value_us;
        if (value_us > max_recorded_) max_recorded_ = value_us;
    }
    buckets_[bucket_for(value_us)]++;
    count_++;
    sum_us_ += value_us;
}

double Histogram::mean() const {
    return count_ == 0 ? 0.0 : sum_us_ / static_cast<double>(count_);
}

double Histogram::percentile(double p) const {
    if (count_ == 0) return 0.0;
    const double target = (p / 100.0) * static_cast<double>(count_);
    std::uint64_t running = 0;
    for (std::size_t i = 0; i < buckets_.size(); ++i) {
        running += buckets_[i];
        if (static_cast<double>(running) >= target) {
            // linear interpolation within the bucket
            const double lo = lower_edge(i);
            const double hi = upper_edge(i);
            const double bucket_count = static_cast<double>(buckets_[i]);
            if (bucket_count <= 0.0) return lo;
            const double over = static_cast<double>(running) - target;
            const double frac = 1.0 - (over / bucket_count);
            return lo + std::max(0.0, std::min(1.0, frac)) * (hi - lo);
        }
    }
    return max_recorded_;
}

}  // namespace csim
