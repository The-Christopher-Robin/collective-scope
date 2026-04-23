#include "csim/tracer.hpp"

#include <iomanip>
#include <ostream>
#include <sstream>

namespace csim {

Tracer::Tracer(std::ostream& out, int sample_every_us)
    : out_(out), sample_every_us_(sample_every_us) {}

bool Tracer::should_emit(double t_us) {
    if (sample_every_us_ <= 0) return true;
    if (t_us - last_sample_us_ >= static_cast<double>(sample_every_us_)) {
        last_sample_us_ = t_us;
        return true;
    }
    return false;
}

void Tracer::emit(const std::string& payload) {
    out_ << payload << '\n';
}

static std::string fmt_double(double v) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(3) << v;
    return os.str();
}

void Tracer::step_begin(double t_us, int iter, int step, const std::string& phase) {
    if (!should_emit(t_us)) return;
    std::ostringstream os;
    os << "{\"ev\":\"step_begin\",\"t_us\":" << fmt_double(t_us)
       << ",\"iter\":" << iter << ",\"step\":" << step
       << ",\"phase\":\"" << phase << "\"}";
    emit(os.str());
}

void Tracer::step_end(double t_us, int iter, int step, const std::string& phase,
                      double duration_us) {
    std::ostringstream os;
    os << "{\"ev\":\"step_end\",\"t_us\":" << fmt_double(t_us)
       << ",\"iter\":" << iter << ",\"step\":" << step
       << ",\"phase\":\"" << phase
       << "\",\"dur_us\":" << fmt_double(duration_us) << "}";
    emit(os.str());
}

void Tracer::ecn_mark(double t_us, std::size_t src, std::size_t dst,
                      double queue_bytes) {
    if (!should_emit(t_us)) return;
    std::ostringstream os;
    os << "{\"ev\":\"ecn_mark\",\"t_us\":" << fmt_double(t_us)
       << ",\"src\":" << src << ",\"dst\":" << dst
       << ",\"queue_bytes\":" << fmt_double(queue_bytes) << "}";
    emit(os.str());
}

void Tracer::pfc_pause(double t_us, std::size_t src, std::size_t dst,
                       double queue_bytes, double pause_us) {
    std::ostringstream os;
    os << "{\"ev\":\"pfc_pause\",\"t_us\":" << fmt_double(t_us)
       << ",\"src\":" << src << ",\"dst\":" << dst
       << ",\"queue_bytes\":" << fmt_double(queue_bytes)
       << ",\"pause_us\":" << fmt_double(pause_us) << "}";
    emit(os.str());
}

void Tracer::cnp_delivered(double t_us, std::size_t src, std::size_t dst,
                           double new_rate_gbps) {
    if (!should_emit(t_us)) return;
    std::ostringstream os;
    os << "{\"ev\":\"cnp\",\"t_us\":" << fmt_double(t_us)
       << ",\"src\":" << src << ",\"dst\":" << dst
       << ",\"rate_gbps\":" << fmt_double(new_rate_gbps) << "}";
    emit(os.str());
}

void Tracer::collective_complete(double t_us, int iter, double latency_us) {
    std::ostringstream os;
    os << "{\"ev\":\"collective_complete\",\"t_us\":" << fmt_double(t_us)
       << ",\"iter\":" << iter
       << ",\"latency_us\":" << fmt_double(latency_us) << "}";
    emit(os.str());
}

void Tracer::rank_summary(std::size_t rank, std::uint64_t ecn_marks,
                          std::uint64_t pfc_pauses,
                          double p50, double p95, double p99) {
    std::ostringstream os;
    os << "{\"ev\":\"rank_summary\",\"rank\":" << rank
       << ",\"ecn_marks\":" << ecn_marks
       << ",\"pfc_pauses\":" << pfc_pauses
       << ",\"p50_us\":" << fmt_double(p50)
       << ",\"p95_us\":" << fmt_double(p95)
       << ",\"p99_us\":" << fmt_double(p99) << "}";
    emit(os.str());
}

}  // namespace csim
