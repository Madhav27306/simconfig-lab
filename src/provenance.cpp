#include "provenance.hpp"

#include "format.hpp"

#include <utility>

namespace simconfig {
namespace internal {
namespace {

void AddLeaf(std::vector<Leaf>* leaves, std::string path, std::string value) {
  leaves->push_back(Leaf{std::move(path), std::move(value)});
}

void CollectVec(const v1::Vec3& vector, const std::string& prefix,
                std::vector<Leaf>* leaves) {
  if (vector.has_x()) {
    AddLeaf(leaves, prefix + ".x", FormatDouble(vector.x()));
  }
  if (vector.has_y()) {
    AddLeaf(leaves, prefix + ".y", FormatDouble(vector.y()));
  }
  if (vector.has_z()) {
    AddLeaf(leaves, prefix + ".z", FormatDouble(vector.z()));
  }
}

void CollectPose(const v1::Pose& pose, const std::string& prefix,
                 std::vector<Leaf>* leaves) {
  if (pose.has_position_m()) {
    CollectVec(pose.position_m(), prefix + ".position_m", leaves);
  }
  if (pose.has_heading_deg()) {
    AddLeaf(leaves, prefix + ".heading_deg", FormatDouble(pose.heading_deg()));
  }
}

void CollectWaypoint(const v1::Waypoint& waypoint, const std::string& prefix,
                     std::vector<Leaf>* leaves) {
  if (waypoint.has_position_m()) {
    CollectVec(waypoint.position_m(), prefix + ".position_m", leaves);
  }
  if (waypoint.has_speed_mps()) {
    AddLeaf(leaves, prefix + ".speed_mps", FormatDouble(waypoint.speed_mps()));
  }
  if (waypoint.has_heading_deg()) {
    AddLeaf(leaves, prefix + ".heading_deg",
            FormatDouble(waypoint.heading_deg()));
  }
}

void CollectActor(const v1::Actor& actor, std::vector<Leaf>* leaves) {
  const std::string prefix = "scenario.actors[" + std::string(actor.id()) + "]";
  if (!actor.id().empty()) {
    AddLeaf(leaves, prefix + ".id", QuoteString(actor.id()));
  }
  if (actor.has_name()) {
    AddLeaf(leaves, prefix + ".name", QuoteString(actor.name()));
  }
  if (actor.has_type()) {
    AddLeaf(leaves, prefix + ".type", ActorTypeName(actor.type()));
  }
  if (actor.has_model()) {
    AddLeaf(leaves, prefix + ".model", QuoteString(actor.model()));
  }
  if (actor.has_pose()) {
    CollectPose(actor.pose(), prefix + ".pose", leaves);
  }
  if (actor.has_initial_speed_mps()) {
    AddLeaf(leaves, prefix + ".initial_speed_mps",
            FormatDouble(actor.initial_speed_mps()));
  }
  if (actor.has_route_id() && !actor.route_id().empty()) {
    AddLeaf(leaves, prefix + ".route_id", QuoteString(actor.route_id()));
  }
}

void CollectRoute(const v1::Route& route, std::vector<Leaf>* leaves) {
  const std::string prefix = "scenario.routes[" + std::string(route.id()) + "]";
  if (!route.id().empty()) {
    AddLeaf(leaves, prefix + ".id", QuoteString(route.id()));
  }
  if (route.has_name()) {
    AddLeaf(leaves, prefix + ".name", QuoteString(route.name()));
  }
  if (route.has_loop()) {
    AddLeaf(leaves, prefix + ".loop", route.loop() ? "true" : "false");
  }
  for (int i = 0; i < route.waypoints_size(); ++i) {
    CollectWaypoint(route.waypoints(i),
                    prefix + ".waypoints[" + std::to_string(i) + "]", leaves);
  }
}

void CollectSensor(const v1::Sensor& sensor, const std::string& prefix,
                   std::vector<Leaf>* leaves) {
  if (!sensor.id().empty()) {
    AddLeaf(leaves, prefix + ".id", QuoteString(sensor.id()));
  }
  if (sensor.has_name()) {
    AddLeaf(leaves, prefix + ".name", QuoteString(sensor.name()));
  }
  if (sensor.has_type()) {
    AddLeaf(leaves, prefix + ".type", SensorTypeName(sensor.type()));
  }
  if (sensor.has_mount_frame()) {
    AddLeaf(leaves, prefix + ".mount_frame", QuoteString(sensor.mount_frame()));
  }
  if (sensor.has_mount_offset_m()) {
    CollectVec(sensor.mount_offset_m(), prefix + ".mount_offset_m", leaves);
  }
  if (sensor.has_update_rate_hz()) {
    AddLeaf(leaves, prefix + ".update_rate_hz",
            FormatDouble(sensor.update_rate_hz()));
  }
  if (sensor.has_horizontal_fov_deg()) {
    AddLeaf(leaves, prefix + ".horizontal_fov_deg",
            FormatDouble(sensor.horizontal_fov_deg()));
  }
  if (sensor.has_range_m()) {
    AddLeaf(leaves, prefix + ".range_m", FormatDouble(sensor.range_m()));
  }
  if (sensor.has_resolution_x()) {
    AddLeaf(leaves, prefix + ".resolution_x",
            std::to_string(sensor.resolution_x()));
  }
  if (sensor.has_resolution_y()) {
    AddLeaf(leaves, prefix + ".resolution_y",
            std::to_string(sensor.resolution_y()));
  }
  if (sensor.has_channels()) {
    AddLeaf(leaves, prefix + ".channels", std::to_string(sensor.channels()));
  }
}

void CollectSensorSet(const v1::SensorSet& sensor_set,
                      std::vector<Leaf>* leaves) {
  const std::string prefix =
      "scenario.sensor_sets[" + std::string(sensor_set.id()) + "]";
  if (!sensor_set.id().empty()) {
    AddLeaf(leaves, prefix + ".id", QuoteString(sensor_set.id()));
  }
  if (sensor_set.has_name()) {
    AddLeaf(leaves, prefix + ".name", QuoteString(sensor_set.name()));
  }
  if (sensor_set.has_attached_actor_id() &&
      !sensor_set.attached_actor_id().empty()) {
    AddLeaf(leaves, prefix + ".attached_actor_id",
            QuoteString(sensor_set.attached_actor_id()));
  }
  for (const v1::Sensor& sensor : sensor_set.sensors()) {
    CollectSensor(sensor, prefix + ".sensors[" + std::string(sensor.id()) + "]",
                  leaves);
  }
}

void CollectEnvironment(const v1::Environment& environment,
                        std::vector<Leaf>* leaves) {
  const std::string prefix = "scenario.environment";
  if (environment.has_map_name()) {
    AddLeaf(leaves, prefix + ".map_name", QuoteString(environment.map_name()));
  }
  if (environment.has_time_of_day_hours()) {
    AddLeaf(leaves, prefix + ".time_of_day_hours",
            FormatDouble(environment.time_of_day_hours()));
  }
  if (environment.has_weather()) {
    AddLeaf(leaves, prefix + ".weather", WeatherName(environment.weather()));
  }
  if (environment.has_visibility_m()) {
    AddLeaf(leaves, prefix + ".visibility_m",
            FormatDouble(environment.visibility_m()));
  }
  if (environment.has_precipitation_mm_per_h()) {
    AddLeaf(leaves, prefix + ".precipitation_mm_per_h",
            FormatDouble(environment.precipitation_mm_per_h()));
  }
  if (environment.has_temperature_c()) {
    AddLeaf(leaves, prefix + ".temperature_c",
            FormatDouble(environment.temperature_c()));
  }
  if (environment.has_wind_speed_mps()) {
    AddLeaf(leaves, prefix + ".wind_speed_mps",
            FormatDouble(environment.wind_speed_mps()));
  }
  if (environment.has_wind_direction_deg()) {
    AddLeaf(leaves, prefix + ".wind_direction_deg",
            FormatDouble(environment.wind_direction_deg()));
  }
  if (environment.has_gravity_mps2()) {
    CollectVec(environment.gravity_mps2(), prefix + ".gravity_mps2", leaves);
  }
  if (environment.has_friction_coefficient()) {
    AddLeaf(leaves, prefix + ".friction_coefficient",
            FormatDouble(environment.friction_coefficient()));
  }
}

void CollectScenario(const v1::Scenario& scenario, std::vector<Leaf>* leaves) {
  if (scenario.has_id()) {
    AddLeaf(leaves, "scenario.id", QuoteString(scenario.id()));
  }
  if (scenario.has_name()) {
    AddLeaf(leaves, "scenario.name", QuoteString(scenario.name()));
  }
  if (scenario.has_description()) {
    AddLeaf(leaves, "scenario.description", QuoteString(scenario.description()));
  }
  if (scenario.has_duration_s()) {
    AddLeaf(leaves, "scenario.duration_s", FormatDouble(scenario.duration_s()));
  }
  if (scenario.has_timestep_s()) {
    AddLeaf(leaves, "scenario.timestep_s", FormatDouble(scenario.timestep_s()));
  }
  if (scenario.has_random_seed()) {
    AddLeaf(leaves, "scenario.random_seed",
            std::to_string(scenario.random_seed()));
  }
  if (scenario.has_environment()) {
    CollectEnvironment(scenario.environment(), leaves);
  }
  for (const v1::Actor& actor : scenario.actors()) {
    CollectActor(actor, leaves);
  }
  for (const v1::Route& route : scenario.routes()) {
    CollectRoute(route, leaves);
  }
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    CollectSensorSet(sensor_set, leaves);
  }
}

std::vector<std::string> ClearPrefixes(const v1::ScenarioDocument& overlay) {
  std::vector<std::string> prefixes;
  const v1::Scenario& scenario = overlay.scenario();
  for (const v1::Actor& actor : scenario.actors()) {
    if (actor.has_route_id() && actor.route_id().empty() &&
        !actor.id().empty()) {
      prefixes.push_back("scenario.actors[" + std::string(actor.id()) +
                         "].route_id");
    }
  }
  for (const v1::Route& route : scenario.routes()) {
    if (route.waypoints_size() > 0 && !route.id().empty()) {
      prefixes.push_back("scenario.routes[" + std::string(route.id()) +
                         "].waypoints");
    }
  }
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    if (sensor_set.has_attached_actor_id() &&
        sensor_set.attached_actor_id().empty() && !sensor_set.id().empty()) {
      prefixes.push_back("scenario.sensor_sets[" +
                         std::string(sensor_set.id()) + "].attached_actor_id");
    }
  }
  return prefixes;
}

void ErasePrefix(ProvenanceMap* provenance, const std::string& prefix) {
  for (auto it = provenance->begin(); it != provenance->end();) {
    const std::string& key = it->first;
    const bool match =
        key == prefix ||
        (key.size() > prefix.size() &&
         key.compare(0, prefix.size(), prefix) == 0 &&
         (key[prefix.size()] == '.' || key[prefix.size()] == '['));
    if (match) {
      it = provenance->erase(it);
    } else {
      ++it;
    }
  }
}

}  // namespace

std::vector<Leaf> CollectLeaves(const v1::ScenarioDocument& document) {
  std::vector<Leaf> leaves;
  if (document.has_schema_version()) {
    AddLeaf(&leaves, "schema_version", QuoteString(document.schema_version()));
  }
  if (document.has_scenario()) {
    CollectScenario(document.scenario(), &leaves);
  }
  return leaves;
}

void ApplyProvenance(ProvenanceMap* provenance,
                     const v1::ScenarioDocument& overlay, ConfigLayer layer,
                     const std::filesystem::path& source) {
  for (const std::string& prefix : ClearPrefixes(overlay)) {
    ErasePrefix(provenance, prefix);
  }
  for (const Leaf& leaf : CollectLeaves(overlay)) {
    (*provenance)[leaf.path] = TrackedValue{leaf.value, layer, source};
  }
}

}  // namespace internal
}  // namespace simconfig
