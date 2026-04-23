#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace csim {

// Emits structured JSONL trace events. One line per event so the Python side
// can stream-parse without building a full AST in memory.
class Tracer {
public:
    Tracer(std::ostream& out, int sample_every_us);

    void step_begin(double t_us, int iter, int step, const std::string& phase);
    void step_end(double t_us, int iter, int step, const std::string& phase,
                  double duration_us);

    void ecn_mark(double t_us, std::size_t src, std::size_t dst,
                  double queue_bytes);
    void pfc_pause(double t_us, std::size_t src, std::size_t dst,
                   double queue_bytes, double pause_us);
    void cnp_delivered(double t_us, std::size_t src, std::size_t dst,
                       double new_rate_gbps);

    void collective_complete(double t_us, int iter, double latency_us);

    void rank_summary(std::size_t rank, std::uint64_t ecn_marks,
                      std::uint64_t pfc_pauses,
                      double p50, double p95, double p99);

private:
    std::ostream& out_;
    int sample_every_us_;
    double last_sample_us_ = -1.0e18;

    bool should_emit(double t_us);
    void emit(const std::string& payload);
};

}  // namespace csim
