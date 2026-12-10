#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#include "simconfig/layers.hpp"
#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

struct TrackedValue {
  std::string value;
  ConfigLayer layer;
  std::filesystem::path source;
};

using ProvenanceMap = std::unordered_map<std::string, TrackedValue>;

struct Leaf {
  std::string path;
  std::string value;
};

// Present leaf values, in schema order. Actor, route, sensor set, and sensor
// paths are keyed by id. Waypoints use the list index.
std::vector<Leaf> CollectLeaves(const v1::ScenarioDocument& document);

// Record fields set on `overlay`. A waypoint list replaces the previous list.
// An explicitly empty route_id or attached_actor_id clears that field.
void ApplyProvenance(ProvenanceMap* provenance,
                     const v1::ScenarioDocument& overlay, ConfigLayer layer,
                     const std::filesystem::path& source);

}  // namespace internal
}  // namespace simconfig
