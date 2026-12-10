#include "merge.hpp"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace simconfig {
namespace internal {
namespace {

template <typename T, typename MergeFn>
std::vector<T> MergeById(const google::protobuf::RepeatedPtrField<T>& base,
                         const google::protobuf::RepeatedPtrField<T>& overlay,
                         MergeFn merge) {
  std::vector<T> merged;
  std::unordered_map<std::string, std::size_t> index;
  merged.reserve(static_cast<std::size_t>(base.size() + overlay.size()));
  for (const T& item : base) {
    index.emplace(std::string(item.id()), merged.size());
    merged.push_back(item);
  }
  for (const T& item : overlay) {
    const std::string id(item.id());
    const auto found = index.find(id);
    if (found == index.end()) {
      index.emplace(id, merged.size());
      merged.push_back(item);
    } else {
      merged[found->second] = merge(merged[found->second], item);
    }
  }
  return merged;
}

template <typename T>
void AssignAll(google::protobuf::RepeatedPtrField<T>* field,
               std::vector<T> items) {
  field->Clear();
  for (T& item : items) {
    *field->Add() = std::move(item);
  }
}

void MergeVec(const v1::Vec3& base, const v1::Vec3& overlay, v1::Vec3* out) {
  *out = base;
  if (overlay.has_x()) {
    out->set_x(overlay.x());
  }
  if (overlay.has_y()) {
    out->set_y(overlay.y());
  }
  if (overlay.has_z()) {
    out->set_z(overlay.z());
  }
}

void MergePose(const v1::Pose& base, const v1::Pose& overlay, v1::Pose* out) {
  *out = base;
  if (overlay.has_position_m()) {
    v1::Vec3 position;
    MergeVec(base.position_m(), overlay.position_m(), &position);
    *out->mutable_position_m() = position;
  }
  if (overlay.has_heading_deg()) {
    out->set_heading_deg(overlay.heading_deg());
  }
}

v1::Actor MergeActor(const v1::Actor& base, const v1::Actor& overlay) {
  v1::Actor out = base;
  if (!overlay.id().empty()) {
    out.set_id(overlay.id());
  }
  if (overlay.has_name()) {
    out.set_name(overlay.name());
  }
  if (overlay.has_type()) {
    out.set_type(overlay.type());
  }
  if (overlay.has_model()) {
    out.set_model(overlay.model());
  }
  if (overlay.has_pose()) {
    v1::Pose pose;
    MergePose(base.pose(), overlay.pose(), &pose);
    *out.mutable_pose() = pose;
  }
  if (overlay.has_initial_speed_mps()) {
    out.set_initial_speed_mps(overlay.initial_speed_mps());
  }
  if (overlay.has_route_id()) {
    if (overlay.route_id().empty()) {
      out.clear_route_id();
    } else {
      out.set_route_id(overlay.route_id());
    }
  }
  return out;
}

v1::Route MergeRoute(const v1::Route& base, const v1::Route& overlay) {
  v1::Route out = base;
  if (!overlay.id().empty()) {
    out.set_id(overlay.id());
  }
  if (overlay.has_name()) {
    out.set_name(overlay.name());
  }
  if (overlay.has_loop()) {
    out.set_loop(overlay.loop());
  }
  if (overlay.waypoints_size() > 0) {
    out.clear_waypoints();
    for (const v1::Waypoint& waypoint : overlay.waypoints()) {
      *out.add_waypoints() = waypoint;
    }
  }
  return out;
}

v1::Sensor MergeSensor(const v1::Sensor& base, const v1::Sensor& overlay) {
  v1::Sensor out = base;
  if (!overlay.id().empty()) {
    out.set_id(overlay.id());
  }
  if (overlay.has_name()) {
    out.set_name(overlay.name());
  }
  if (overlay.has_type()) {
    out.set_type(overlay.type());
  }
  if (overlay.has_mount_frame()) {
    out.set_mount_frame(overlay.mount_frame());
  }
  if (overlay.has_mount_offset_m()) {
    v1::Vec3 offset;
    MergeVec(base.mount_offset_m(), overlay.mount_offset_m(), &offset);
    *out.mutable_mount_offset_m() = offset;
  }
  if (overlay.has_update_rate_hz()) {
    out.set_update_rate_hz(overlay.update_rate_hz());
  }
  if (overlay.has_horizontal_fov_deg()) {
    out.set_horizontal_fov_deg(overlay.horizontal_fov_deg());
  }
  if (overlay.has_range_m()) {
    out.set_range_m(overlay.range_m());
  }
  if (overlay.has_resolution_x()) {
    out.set_resolution_x(overlay.resolution_x());
  }
  if (overlay.has_resolution_y()) {
    out.set_resolution_y(overlay.resolution_y());
  }
  if (overlay.has_channels()) {
    out.set_channels(overlay.channels());
  }
  return out;
}

v1::SensorSet MergeSensorSet(const v1::SensorSet& base,
                             const v1::SensorSet& overlay) {
  v1::SensorSet out = base;
  if (!overlay.id().empty()) {
    out.set_id(overlay.id());
  }
  if (overlay.has_name()) {
    out.set_name(overlay.name());
  }
  if (overlay.has_attached_actor_id()) {
    if (overlay.attached_actor_id().empty()) {
      out.clear_attached_actor_id();
    } else {
      out.set_attached_actor_id(overlay.attached_actor_id());
    }
  }
  if (overlay.sensors_size() > 0) {
    AssignAll(out.mutable_sensors(),
              MergeById(base.sensors(), overlay.sensors(), MergeSensor));
  }
  return out;
}

void MergeEnvironment(const v1::Environment& base, const v1::Environment& overlay,
                      v1::Environment* out) {
  *out = base;
  if (overlay.has_map_name()) {
    out->set_map_name(overlay.map_name());
  }
  if (overlay.has_time_of_day_hours()) {
    out->set_time_of_day_hours(overlay.time_of_day_hours());
  }
  if (overlay.has_weather()) {
    out->set_weather(overlay.weather());
  }
  if (overlay.has_visibility_m()) {
    out->set_visibility_m(overlay.visibility_m());
  }
  if (overlay.has_precipitation_mm_per_h()) {
    out->set_precipitation_mm_per_h(overlay.precipitation_mm_per_h());
  }
  if (overlay.has_temperature_c()) {
    out->set_temperature_c(overlay.temperature_c());
  }
  if (overlay.has_wind_speed_mps()) {
    out->set_wind_speed_mps(overlay.wind_speed_mps());
  }
  if (overlay.has_wind_direction_deg()) {
    out->set_wind_direction_deg(overlay.wind_direction_deg());
  }
  if (overlay.has_gravity_mps2()) {
    v1::Vec3 gravity;
    MergeVec(base.gravity_mps2(), overlay.gravity_mps2(), &gravity);
    *out->mutable_gravity_mps2() = gravity;
  }
  if (overlay.has_friction_coefficient()) {
    out->set_friction_coefficient(overlay.friction_coefficient());
  }
}

void MergeScenario(const v1::Scenario& base, const v1::Scenario& overlay,
                   v1::Scenario* out) {
  *out = base;
  if (overlay.has_id()) {
    out->set_id(overlay.id());
  }
  if (overlay.has_name()) {
    out->set_name(overlay.name());
  }
  if (overlay.has_description()) {
    out->set_description(overlay.description());
  }
  if (overlay.has_duration_s()) {
    out->set_duration_s(overlay.duration_s());
  }
  if (overlay.has_timestep_s()) {
    out->set_timestep_s(overlay.timestep_s());
  }
  if (overlay.has_random_seed()) {
    out->set_random_seed(overlay.random_seed());
  }
  if (overlay.has_environment()) {
    v1::Environment environment;
    MergeEnvironment(base.environment(), overlay.environment(), &environment);
    *out->mutable_environment() = environment;
  }
  if (overlay.actors_size() > 0) {
    AssignAll(out->mutable_actors(),
              MergeById(base.actors(), overlay.actors(), MergeActor));
  }
  if (overlay.routes_size() > 0) {
    AssignAll(out->mutable_routes(),
              MergeById(base.routes(), overlay.routes(), MergeRoute));
  }
  if (overlay.sensor_sets_size() > 0) {
    AssignAll(out->mutable_sensor_sets(),
              MergeById(base.sensor_sets(), overlay.sensor_sets(),
                        MergeSensorSet));
  }
}

}  // namespace

v1::ScenarioDocument MergeDocuments(const v1::ScenarioDocument& base,
                                    const v1::ScenarioDocument& overlay) {
  v1::ScenarioDocument out;
  if (overlay.has_schema_version()) {
    out.set_schema_version(overlay.schema_version());
  } else if (base.has_schema_version()) {
    out.set_schema_version(base.schema_version());
  }
  MergeScenario(base.scenario(), overlay.scenario(), out.mutable_scenario());
  return out;
}

}  // namespace internal
}  // namespace simconfig
