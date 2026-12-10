#include "validate.hpp"

#include <string>
#include <unordered_set>
#include <utility>

namespace simconfig {
namespace internal {
namespace {

void AddDuplicateIds(const std::string& filename, const std::string& kind,
                     const std::vector<std::string>& ids,
                     std::vector<std::string>* errors) {
  std::unordered_set<std::string> seen;
  for (const std::string& id : ids) {
    if (id.empty()) {
      errors->push_back(filename + ": " + kind + " is missing id");
      continue;
    }
    if (!seen.insert(id).second) {
      errors->push_back(filename + ": duplicate " + kind + " id \"" + id +
                        "\"");
    }
  }
}

const char* ResolvedPrefix() { return "resolved config: "; }

}  // namespace

void CheckLocalIds(const std::string& filename,
                   const v1::ScenarioDocument& document,
                   std::vector<std::string>* errors) {
  if (!document.has_scenario()) {
    return;
  }
  const v1::Scenario& scenario = document.scenario();
  std::vector<std::string> actor_ids;
  std::vector<std::string> route_ids;
  std::vector<std::string> set_ids;
  actor_ids.reserve(static_cast<std::size_t>(scenario.actors_size()));
  route_ids.reserve(static_cast<std::size_t>(scenario.routes_size()));
  set_ids.reserve(static_cast<std::size_t>(scenario.sensor_sets_size()));
  for (const v1::Actor& actor : scenario.actors()) {
    actor_ids.emplace_back(actor.id());
  }
  for (const v1::Route& route : scenario.routes()) {
    route_ids.emplace_back(route.id());
  }
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    set_ids.emplace_back(sensor_set.id());
    std::vector<std::string> sensor_ids;
    sensor_ids.reserve(static_cast<std::size_t>(sensor_set.sensors_size()));
    for (const v1::Sensor& sensor : sensor_set.sensors()) {
      sensor_ids.emplace_back(sensor.id());
    }
    const std::string kind =
        "sensor in set \"" + std::string(sensor_set.id()) + "\"";
    AddDuplicateIds(filename, kind, sensor_ids, errors);
  }
  AddDuplicateIds(filename, "actor", actor_ids, errors);
  AddDuplicateIds(filename, "route", route_ids, errors);
  AddDuplicateIds(filename, "sensor set", set_ids, errors);
}

void ValidateResolved(const v1::ScenarioDocument& document,
                      std::vector<std::string>* errors) {
  const std::string prefix = ResolvedPrefix();
  if (!document.has_schema_version() || document.schema_version().empty()) {
    errors->push_back(prefix + "schema_version is required");
  } else if (document.schema_version() != "1") {
    errors->push_back(prefix + "unsupported schema_version \"" +
                      std::string(document.schema_version()) +
                      "\" (expected \"1\")");
  }
  if (!document.has_scenario()) {
    errors->push_back(prefix + "scenario is required");
    return;
  }

  const v1::Scenario& scenario = document.scenario();
  if (!scenario.has_id() || scenario.id().empty()) {
    errors->push_back(prefix + "scenario.id is required");
  }
  if (!scenario.has_name() || scenario.name().empty()) {
    errors->push_back(prefix + "scenario.name is required");
  }
  if (!scenario.has_duration_s() || scenario.duration_s() <= 0.0) {
    errors->push_back(prefix + "scenario.duration_s must be positive");
  }
  if (!scenario.has_timestep_s() || scenario.timestep_s() <= 0.0) {
    errors->push_back(prefix + "scenario.timestep_s must be positive");
  }
  if (scenario.has_duration_s() && scenario.has_timestep_s() &&
      scenario.timestep_s() > 0.0 && scenario.duration_s() > 0.0 &&
      scenario.timestep_s() > scenario.duration_s()) {
    errors->push_back(prefix +
                      "scenario.timestep_s must not exceed duration_s");
  }

  if (!scenario.has_environment() || !scenario.environment().has_map_name() ||
      scenario.environment().map_name().empty()) {
    errors->push_back(prefix + "environment.map_name is required");
  } else {
    const v1::Environment& environment = scenario.environment();
    if (environment.has_time_of_day_hours() &&
        (environment.time_of_day_hours() < 0.0 ||
         environment.time_of_day_hours() >= 24.0)) {
      errors->push_back(prefix +
                        "environment.time_of_day_hours must be in [0, 24)");
    }
    if (environment.has_visibility_m() && environment.visibility_m() < 0.0) {
      errors->push_back(prefix + "environment.visibility_m must be >= 0");
    }
    if (environment.has_precipitation_mm_per_h() &&
        environment.precipitation_mm_per_h() < 0.0) {
      errors->push_back(prefix +
                        "environment.precipitation_mm_per_h must be >= 0");
    }
    if (environment.has_wind_speed_mps() &&
        environment.wind_speed_mps() < 0.0) {
      errors->push_back(prefix + "environment.wind_speed_mps must be >= 0");
    }
    if (environment.has_wind_direction_deg() &&
        (environment.wind_direction_deg() < 0.0 ||
         environment.wind_direction_deg() >= 360.0)) {
      errors->push_back(prefix +
                        "environment.wind_direction_deg must be in [0, 360)");
    }
    if (environment.has_friction_coefficient() &&
        environment.friction_coefficient() < 0.0) {
      errors->push_back(prefix +
                        "environment.friction_coefficient must be >= 0");
    }
  }

  std::unordered_set<std::string> actor_ids;
  std::unordered_set<std::string> route_ids;
  for (const v1::Actor& actor : scenario.actors()) {
    const std::string id(actor.id());
    if (id.empty()) {
      errors->push_back(prefix + "actor is missing id");
      continue;
    }
    if (!actor_ids.insert(id).second) {
      errors->push_back(prefix + "duplicate actor id \"" + id + "\"");
    }
    if (!actor.has_type() || actor.type() == v1::ACTOR_TYPE_UNSPECIFIED) {
      errors->push_back(prefix + "actor \"" + id + "\" type is required");
    }
    if (actor.has_initial_speed_mps() && actor.initial_speed_mps() < 0.0) {
      errors->push_back(prefix + "actor \"" + id +
                        "\" initial_speed_mps must be >= 0");
    }
  }

  for (const v1::Route& route : scenario.routes()) {
    const std::string id(route.id());
    if (id.empty()) {
      errors->push_back(prefix + "route is missing id");
      continue;
    }
    if (!route_ids.insert(id).second) {
      errors->push_back(prefix + "duplicate route id \"" + id + "\"");
    }
    if (route.waypoints_size() < 2) {
      errors->push_back(prefix + "route \"" + id +
                        "\" needs at least 2 waypoints");
    }
    int index = 1;
    for (const v1::Waypoint& waypoint : route.waypoints()) {
      if (!waypoint.has_position_m()) {
        errors->push_back(prefix + "route \"" + id + "\" waypoint " +
                          std::to_string(index) + " is missing position_m");
      }
      if (waypoint.has_speed_mps() && waypoint.speed_mps() < 0.0) {
        errors->push_back(prefix + "route \"" + id + "\" waypoint " +
                          std::to_string(index) + " speed_mps must be >= 0");
      }
      ++index;
    }
  }

  for (const v1::Actor& actor : scenario.actors()) {
    if (!actor.has_route_id() || actor.route_id().empty()) {
      continue;
    }
    const std::string route_id(actor.route_id());
    if (route_ids.find(route_id) == route_ids.end()) {
      errors->push_back(prefix + "actor \"" + std::string(actor.id()) +
                        "\" references unknown route \"" + route_id + "\"");
    }
  }

  std::unordered_set<std::string> set_ids;
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    const std::string id(sensor_set.id());
    if (id.empty()) {
      errors->push_back(prefix + "sensor set is missing id");
      continue;
    }
    if (!set_ids.insert(id).second) {
      errors->push_back(prefix + "duplicate sensor set id \"" + id + "\"");
    }
    if (sensor_set.has_attached_actor_id() &&
        !sensor_set.attached_actor_id().empty() &&
        actor_ids.find(std::string(sensor_set.attached_actor_id())) ==
            actor_ids.end()) {
      errors->push_back(prefix + "sensor set \"" + id +
                        "\" references unknown actor \"" +
                        std::string(sensor_set.attached_actor_id()) + "\"");
    }
    std::unordered_set<std::string> sensor_ids;
    for (const v1::Sensor& sensor : sensor_set.sensors()) {
      const std::string sensor_id(sensor.id());
      if (sensor_id.empty()) {
        errors->push_back(prefix + "sensor set \"" + id +
                          "\" has a sensor missing id");
        continue;
      }
      if (!sensor_ids.insert(sensor_id).second) {
        errors->push_back(prefix + "sensor set \"" + id +
                          "\" has duplicate sensor id \"" + sensor_id + "\"");
      }
      if (!sensor.has_type() ||
          sensor.type() == v1::SENSOR_TYPE_UNSPECIFIED) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" type is required");
      }
      if (sensor.has_update_rate_hz() && sensor.update_rate_hz() <= 0.0) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" update_rate_hz must be positive");
      }
      if (sensor.has_horizontal_fov_deg() &&
          (sensor.horizontal_fov_deg() <= 0.0 ||
           sensor.horizontal_fov_deg() > 360.0)) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" horizontal_fov_deg must be in (0, 360]");
      }
      if (sensor.has_range_m() && sensor.range_m() <= 0.0) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" range_m must be positive");
      }
      if (sensor.has_resolution_x() && sensor.resolution_x() <= 0) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" resolution_x must be positive");
      }
      if (sensor.has_resolution_y() && sensor.resolution_y() <= 0) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" resolution_y must be positive");
      }
      if (sensor.has_channels() && sensor.channels() <= 0) {
        errors->push_back(prefix + "sensor \"" + sensor_id +
                          "\" channels must be positive");
      }
    }
  }
}

}  // namespace internal
}  // namespace simconfig
