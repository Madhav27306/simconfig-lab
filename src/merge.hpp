#pragma once

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

// Overlay fields that are present replace the base. Actors, routes, and
// sensor sets are matched by id. `extends` is not copied.
v1::ScenarioDocument MergeDocuments(const v1::ScenarioDocument& base,
                                    const v1::ScenarioDocument& overlay);

}  // namespace internal
}  // namespace simconfig
