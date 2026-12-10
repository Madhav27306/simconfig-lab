#include "validate.hpp"

#include "format.hpp"
#include "simconfig/layers.hpp"
#include "simconfig/loader.hpp"

#include <cctype>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>

namespace simconfig {
namespace {

bool IsCode(const std::string& code) {
  if (code.size() < 3 || code.find('.') == std::string::npos) {
    return false;
  }
  for (const char ch : code) {
    if (!(std::islower(static_cast<unsigned char>(ch)) ||
          std::isdigit(static_cast<unsigned char>(ch)) || ch == '.' ||
          ch == '_')) {
      return false;
    }
  }
  return true;
}

void AdoptDiagnostics(const std::vector<std::string>& errors,
                      ValidationResult* result) {
  result->errors = errors;
  for (const std::string& error : errors) {
    const std::size_t colon = error.find(": ");
    if (colon == std::string::npos) {
      continue;
    }
    Diagnostic diagnostic;
    diagnostic.code = error.substr(0, colon);
    if (!IsCode(diagnostic.code)) {
      continue;
    }
    diagnostic.detail = error.substr(colon + 2);
    result->diagnostics.push_back(std::move(diagnostic));
  }
}

}  // namespace

std::string ValidationResult::message() const {
  std::ostringstream out;
  for (std::size_t i = 0; i < errors.size(); ++i) {
    if (i != 0) {
      out << '\n';
    }
    out << errors[i];
  }
  return out.str();
}

namespace internal {
namespace {

void Add(std::vector<Diagnostic>* out, std::string code, std::string detail) {
  out->push_back(Diagnostic{std::move(code), std::move(detail)});
}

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

void CheckEnvironment(const v1::Environment& environment,
                      std::vector<Diagnostic>* out) {
  if (environment.has_time_of_day_hours() &&
      (environment.time_of_day_hours() < 0.0 ||
       environment.time_of_day_hours() >= 24.0)) {
    Add(out, "range.time_of_day",
        "environment.time_of_day_hours must be in [0, 24)");
  }
  if (environment.has_visibility_m() &&
      (environment.visibility_m() < 0.0 || environment.visibility_m() > 200000.0)) {
    Add(out, "range.visibility",
        "environment.visibility_m must be in [0, 200000]");
  }
  if (environment.has_precipitation_mm_per_h() &&
      (environment.precipitation_mm_per_h() < 0.0 ||
       environment.precipitation_mm_per_h() > 500.0)) {
    Add(out, "range.precipitation",
        "environment.precipitation_mm_per_h must be in [0, 500]");
  }
  if (environment.has_temperature_c() &&
      (environment.temperature_c() < -80.0 || environment.temperature_c() > 60.0)) {
    Add(out, "range.temperature",
        "environment.temperature_c must be in [-80, 60]");
  }
  if (environment.has_wind_speed_mps() &&
      (environment.wind_speed_mps() < 0.0 || environment.wind_speed_mps() > 150.0)) {
    Add(out, "range.wind_speed",
        "environment.wind_speed_mps must be in [0, 150]");
  }
  if (environment.has_wind_direction_deg() &&
      (environment.wind_direction_deg() < 0.0 ||
       environment.wind_direction_deg() >= 360.0)) {
    Add(out, "range.wind_direction",
        "environment.wind_direction_deg must be in [0, 360)");
  }
  if (environment.has_friction_coefficient() &&
      (environment.friction_coefficient() < 0.0 ||
       environment.friction_coefficient() > 2.0)) {
    Add(out, "range.friction",
        "environment.friction_coefficient must be in [0, 2]");
  }
  if (environment.has_gravity_mps2()) {
    const v1::Vec3& gravity = environment.gravity_mps2();
    if (gravity.has_x() && (gravity.x() < -5.0 || gravity.x() > 5.0)) {
      Add(out, "range.gravity",
          "environment.gravity_mps2.x must be in [-5, 5]");
    }
    if (gravity.has_y() && (gravity.y() < -5.0 || gravity.y() > 5.0)) {
      Add(out, "range.gravity",
          "environment.gravity_mps2.y must be in [-5, 5]");
    }
    if (gravity.has_z() && (gravity.z() < -20.0 || gravity.z() > 0.0)) {
      Add(out, "range.gravity",
          "environment.gravity_mps2.z must be in [-20, 0]");
    }
  }
}

void CheckWeather(const v1::Environment& environment,
                  std::vector<Diagnostic>* out) {
  if (!environment.has_precipitation_mm_per_h()) {
    return;
  }
  const double precipitation = environment.precipitation_mm_per_h();
  const bool named = environment.has_weather();
  const v1::Weather weather =
      named ? environment.weather() : v1::WEATHER_UNSPECIFIED;
  const bool wet =
      weather == v1::WEATHER_RAIN || weather == v1::WEATHER_SNOW;
  if (precipitation > 0.0 && !wet) {
    Add(out, "semantic.weather",
        std::string("weather ") + WeatherName(weather) +
            " is incompatible with precipitation_mm_per_h " +
            FormatDouble(precipitation));
  } else if (precipitation == 0.0 && wet) {
    Add(out, "semantic.weather",
        std::string("weather ") + WeatherName(weather) +
            " requires precipitation_mm_per_h > 0");
  }
}

bool HeadingInRange(double heading) {
  return heading >= -180.0 && heading <= 180.0;
}

bool SpeedInRange(double speed) { return speed >= 0.0 && speed <= 200.0; }

void CheckSensorRanges(const v1::Sensor& sensor, std::vector<Diagnostic>* out) {
  const std::string id(sensor.id());
  if (sensor.has_update_rate_hz() &&
      (sensor.update_rate_hz() <= 0.0 || sensor.update_rate_hz() > 1000.0)) {
    Add(out, "range.update_rate",
        "sensor \"" + id + "\" update_rate_hz must be in (0, 1000]");
  }
  if (sensor.has_horizontal_fov_deg() &&
      (sensor.horizontal_fov_deg() <= 0.0 || sensor.horizontal_fov_deg() > 360.0)) {
    Add(out, "range.fov",
        "sensor \"" + id + "\" horizontal_fov_deg must be in (0, 360]");
  }
  if (sensor.has_range_m() &&
      (sensor.range_m() <= 0.0 || sensor.range_m() > 5000.0)) {
    Add(out, "range.sensor_range",
        "sensor \"" + id + "\" range_m must be in (0, 5000]");
  }
  if (sensor.has_resolution_x() &&
      (sensor.resolution_x() < 1 || sensor.resolution_x() > 8192)) {
    Add(out, "range.resolution",
        "sensor \"" + id + "\" resolution_x must be in [1, 8192]");
  }
  if (sensor.has_resolution_y() &&
      (sensor.resolution_y() < 1 || sensor.resolution_y() > 8192)) {
    Add(out, "range.resolution",
        "sensor \"" + id + "\" resolution_y must be in [1, 8192]");
  }
  if (sensor.has_channels() &&
      (sensor.channels() < 1 || sensor.channels() > 256)) {
    Add(out, "range.channels",
        "sensor \"" + id + "\" channels must be in [1, 256]");
  }
}

bool SensorFieldAllowed(v1::SensorType type, const char* field) {
  switch (type) {
    case v1::SENSOR_TYPE_CAMERA:
      return std::string(field) == "horizontal_fov_deg" ||
             std::string(field) == "range_m" ||
             std::string(field) == "resolution_x" ||
             std::string(field) == "resolution_y";
    case v1::SENSOR_TYPE_LIDAR:
      return std::string(field) == "range_m" || std::string(field) == "channels";
    case v1::SENSOR_TYPE_RADAR:
      return std::string(field) == "horizontal_fov_deg" ||
             std::string(field) == "range_m";
    case v1::SENSOR_TYPE_IMU:
    case v1::SENSOR_TYPE_GNSS:
      return false;
    case v1::SENSOR_TYPE_UNSPECIFIED:
    default:
      return true;
  }
}

void CheckSensorFields(const v1::Sensor& sensor, std::vector<Diagnostic>* out) {
  if (!sensor.has_type() || sensor.type() == v1::SENSOR_TYPE_UNSPECIFIED) {
    return;
  }
  const std::string id(sensor.id());
  const char* fields[] = {"horizontal_fov_deg", "range_m", "resolution_x",
                          "resolution_y", "channels"};
  const bool present[] = {
      sensor.has_horizontal_fov_deg(), sensor.has_range_m(),
      sensor.has_resolution_x(), sensor.has_resolution_y(), sensor.has_channels()};
  for (int i = 0; i < 5; ++i) {
    if (present[i] && !SensorFieldAllowed(sensor.type(), fields[i])) {
      Add(out, "semantic.sensor_field",
          "sensor \"" + id + "\" field " + fields[i] +
              " is incompatible with type " + SensorTypeName(sensor.type()));
    }
  }
}

void CollectDiagnostics(const v1::ScenarioDocument& document,
                        std::vector<Diagnostic>* out) {
  if (!document.has_schema_version() || document.schema_version().empty()) {
    Add(out, "schema.version", "schema_version is required");
  } else if (document.schema_version() != "1") {
    Add(out, "schema.version",
        "unsupported schema_version \"" + std::string(document.schema_version()) +
            "\" (expected \"1\")");
  }
  if (!document.has_scenario()) {
    Add(out, "schema.required", "scenario is required");
    return;
  }

  const v1::Scenario& scenario = document.scenario();
  if (!scenario.has_id() || scenario.id().empty()) {
    Add(out, "schema.required", "scenario.id is required");
  }
  if (!scenario.has_name() || scenario.name().empty()) {
    Add(out, "schema.required", "scenario.name is required");
  }
  if (!scenario.has_duration_s() || scenario.duration_s() <= 0.0) {
    Add(out, "range.duration", "scenario.duration_s must be positive");
  } else if (scenario.duration_s() > 86400.0) {
    Add(out, "range.duration", "scenario.duration_s must be <= 86400");
  }
  if (!scenario.has_timestep_s() || scenario.timestep_s() <= 0.0) {
    Add(out, "range.timestep", "scenario.timestep_s must be positive");
  }
  if (scenario.has_duration_s() && scenario.has_timestep_s() &&
      scenario.timestep_s() > 0.0 && scenario.duration_s() > 0.0 &&
      scenario.timestep_s() > scenario.duration_s()) {
    Add(out, "range.timestep",
        "scenario.timestep_s must not exceed duration_s");
  }

  if (!scenario.has_environment() || !scenario.environment().has_map_name() ||
      scenario.environment().map_name().empty()) {
    Add(out, "schema.required", "environment.map_name is required");
  }
  if (scenario.has_environment()) {
    CheckEnvironment(scenario.environment(), out);
    CheckWeather(scenario.environment(), out);
  }

  std::unordered_set<std::string> actor_ids;
  std::unordered_set<std::string> route_ids;
  for (const v1::Actor& actor : scenario.actors()) {
    const std::string id(actor.id());
    if (id.empty()) {
      Add(out, "schema.missing_id", "actor is missing id");
      continue;
    }
    if (!actor_ids.insert(id).second) {
      Add(out, "schema.duplicate_actor", "duplicate actor id \"" + id + "\"");
    }
    if (!actor.has_type() || actor.type() == v1::ACTOR_TYPE_UNSPECIFIED) {
      Add(out, "schema.actor_type", "actor \"" + id + "\" type is required");
    }
    if (actor.has_initial_speed_mps() &&
        !SpeedInRange(actor.initial_speed_mps())) {
      Add(out, "range.speed",
          "actor \"" + id + "\" initial_speed_mps must be in [0, 200]");
    }
    if (actor.has_pose() && actor.pose().has_heading_deg() &&
        !HeadingInRange(actor.pose().heading_deg())) {
      Add(out, "range.heading",
          "actor \"" + id + "\" heading_deg must be in [-180, 180]");
    }
  }

  for (const v1::Route& route : scenario.routes()) {
    const std::string id(route.id());
    if (id.empty()) {
      Add(out, "schema.missing_id", "route is missing id");
      continue;
    }
    if (!route_ids.insert(id).second) {
      Add(out, "schema.duplicate_route", "duplicate route id \"" + id + "\"");
    }
    if (route.waypoints_size() < 2) {
      Add(out, "schema.waypoints",
          "route \"" + id + "\" needs at least 2 waypoints");
    }
    int index = 1;
    for (const v1::Waypoint& waypoint : route.waypoints()) {
      const std::string where = "route \"" + id + "\" waypoint " +
                                std::to_string(index);
      if (!waypoint.has_position_m()) {
        Add(out, "schema.waypoint", where + " is missing position_m");
      }
      if (waypoint.has_speed_mps() && !SpeedInRange(waypoint.speed_mps())) {
        Add(out, "range.speed", where + " speed_mps must be in [0, 200]");
      }
      if (waypoint.has_heading_deg() &&
          !HeadingInRange(waypoint.heading_deg())) {
        Add(out, "range.heading", where + " heading_deg must be in [-180, 180]");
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
      Add(out, "ref.unknown_route",
          "actor \"" + std::string(actor.id()) +
              "\" references unknown route \"" + route_id + "\"");
    }
  }

  std::unordered_set<std::string> set_ids;
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    const std::string id(sensor_set.id());
    if (id.empty()) {
      Add(out, "schema.missing_id", "sensor set is missing id");
      continue;
    }
    if (!set_ids.insert(id).second) {
      Add(out, "schema.duplicate_sensor_set",
          "duplicate sensor set id \"" + id + "\"");
    }
    if (sensor_set.has_attached_actor_id() &&
        !sensor_set.attached_actor_id().empty() &&
        actor_ids.find(std::string(sensor_set.attached_actor_id())) ==
            actor_ids.end()) {
      Add(out, "ref.unknown_actor",
          "sensor set \"" + id + "\" references unknown actor \"" +
              std::string(sensor_set.attached_actor_id()) + "\"");
    }
    std::unordered_set<std::string> sensor_ids;
    for (const v1::Sensor& sensor : sensor_set.sensors()) {
      const std::string sensor_id(sensor.id());
      if (sensor_id.empty()) {
        Add(out, "schema.missing_id",
            "sensor set \"" + id + "\" has a sensor missing id");
        continue;
      }
      if (!sensor_ids.insert(sensor_id).second) {
        Add(out, "schema.duplicate_sensor",
            "sensor set \"" + id + "\" has duplicate sensor id \"" + sensor_id +
                "\"");
      }
      if (!sensor.has_type() || sensor.type() == v1::SENSOR_TYPE_UNSPECIFIED) {
        Add(out, "schema.sensor_type",
            "sensor \"" + sensor_id + "\" type is required");
      }
      CheckSensorRanges(sensor, out);
      CheckSensorFields(sensor, out);
    }
  }
}

std::string FileLabel(const std::string& source_path) {
  const std::filesystem::path path(source_path);
  const std::string filename = path.filename().generic_string();
  return filename.empty() ? source_path : filename;
}

template <typename Map>
void NoteOne(Map* origins, std::vector<Diagnostic>* conflicts,
             const std::string& key, const std::string& type_name,
             const std::string& source, const std::string& detail_prefix) {
  const auto found = origins->find(key);
  if (found == origins->end()) {
    origins->emplace(key, TypeOrigin{type_name, source});
    return;
  }
  if (found->second.type_name == type_name) {
    return;
  }
  Add(conflicts, "conflict.type",
      detail_prefix + " changed from " + found->second.type_name + " in \"" +
          found->second.source + "\" to " + type_name + " in \"" + source +
          "\"");
  found->second = TypeOrigin{type_name, source};
}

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
  std::vector<Diagnostic> diagnostics;
  CollectDiagnostics(document, &diagnostics);
  for (const Diagnostic& diagnostic : diagnostics) {
    errors->push_back(diagnostic.message());
  }
}

void NoteTypeOverrides(TypeTracker* tracker, const v1::ScenarioDocument& overlay,
                       const std::string& source_path) {
  if (tracker == nullptr || !overlay.has_scenario()) {
    return;
  }
  const std::string source = FileLabel(source_path);
  const v1::Scenario& scenario = overlay.scenario();
  for (const v1::Actor& actor : scenario.actors()) {
    if (actor.id().empty() || !actor.has_type()) {
      continue;
    }
    NoteOne(&tracker->actors, &tracker->conflicts, std::string(actor.id()),
            ActorTypeName(actor.type()), source,
            "actor \"" + std::string(actor.id()) + "\" type");
  }
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    if (sensor_set.id().empty()) {
      continue;
    }
    for (const v1::Sensor& sensor : sensor_set.sensors()) {
      if (sensor.id().empty() || !sensor.has_type()) {
        continue;
      }
      const std::string key =
          std::string(sensor_set.id()) + "/" + std::string(sensor.id());
      NoteOne(&tracker->sensors, &tracker->conflicts, key,
              SensorTypeName(sensor.type()), source,
              "sensor \"" + std::string(sensor.id()) + "\" in set \"" +
                  std::string(sensor_set.id()) + "\" type");
    }
  }
}

void AppendConflictMessages(const TypeTracker& tracker,
                            std::vector<std::string>* errors) {
  for (const Diagnostic& diagnostic : tracker.conflicts) {
    errors->push_back(diagnostic.message());
  }
}

}  // namespace internal

ValidationResult ValidateDocument(const v1::ScenarioDocument& document) {
  ValidationResult result;
  internal::ValidateResolved(document, &result.errors);
  AdoptDiagnostics(result.errors, &result);
  return result;
}

ValidationResult ValidateFile(const std::filesystem::path& path) {
  ValidationResult result;
  const LoadResult loaded = LoadFile(path);
  AdoptDiagnostics(loaded.errors, &result);
  return result;
}

ValidationResult ValidateLayers(const std::filesystem::path& base,
                                const std::filesystem::path& scenario,
                                const std::filesystem::path& local) {
  ValidationResult result;
  const LayeredResult resolved = ResolveLayers(base, scenario, local);
  AdoptDiagnostics(resolved.errors, &result);
  return result;
}

}  // namespace simconfig
