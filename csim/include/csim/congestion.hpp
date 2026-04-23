#pragma once

#include "csim/config.hpp"
#include "csim/flow.hpp"

#include <cstddef>
#include <random>

namespace csim {

// Stateless ECN decision function: given current link queue occupancy,
// return true if the next packet should be ECN-marked under RED-style policy.
bool ecn_should_mark(double queue_bytes, const DcqcnKnobs& k, std::mt19937_64& rng);

// Returns true if the link queue has crossed the PFC pause threshold.
bool pfc_should_pause(double queue_bytes, const DcqcnKnobs& k);

// Returns true if the link queue has drained enough to resume a paused sender.
bool pfc_should_resume(double queue_bytes, const DcqcnKnobs& k);

// DCQCN rate reaction applied when a CNP arrives at the sender.
// Mutates qp.rate_gbps and qp.alpha in place.
void dcqcn_on_cnp(QpState& qp, double now_us, double max_rate_gbps, const DcqcnKnobs& k);

// DCQCN additive increase, called periodically per QP if no recent CNP.
void dcqcn_periodic_ai(QpState& qp, double now_us, double max_rate_gbps, const DcqcnKnobs& k);

}  // namespace csim
