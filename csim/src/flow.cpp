#include "csim/flow.hpp"

// Flow types are plain aggregates defined in the header. This TU exists so the
// library has a concrete object file for flow state and so future additions
// (e.g. retransmit timers) have a natural home without pulling template
// instantiations into headers.

namespace csim {

// Placeholder symbol so the translation unit is non-empty under strict builds.
extern const int kFlowTuMarker;
const int kFlowTuMarker = 0;

}  // namespace csim
