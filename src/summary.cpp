#include "simconfig/summary.hpp"

#include <iomanip>
#include <sstream>
#include <string>
#include <unordered_map>

namespace simconfig {
namespace {

std::string FormatDouble(double value) {
  std::ostringstream out;
  out.setf(std::ios::fixed);
  out << std::setprecision(4) << value;
  std::string text = out.str();
  if (text.find('.') != std::string::npos) {
    while (!text.empty() && text.back() == '0') {
      text.pop_back();
    }
    if (!text.empty() && text.back() == '.') {
      text.pop_back();
    }
  }
  if (text == "-0") {
    text = "0";
  }
  return text;
}

std::string FormatVec(const v1::Vec3& vector) {
  const auto component = [](bool present, double value) {
    return FormatDouble(present ? value : 0.0);
  };
  return "[" + component(vector.has_x(), vector.x()) + ", " +
         component(vector.has_y(), vector.y()) + ", " +
         component(vector.has_z(), vector.z()) + "]";
}

const char* ActorTypeName(v1::ActorType type) {
  switch (type) {
    case v1::ACTOR_TYPE_VEHICLE:
      return "vehicle";
    case v1::ACTOR_TYPE_PEDESTRIAN:
      return "pedestrian";
    case v1::ACTOR_TYPE_CYCLIST:
      return "cyclist";
    case v1::ACTOR_TYPE_STATIC_OBSTACLE:
      return "static obstacle";
    case v1::ACTOR_TYPE_UNSPECIFIED:
    default:
      return "unspecified";
  }
}

const char* SensorTypeName(v1::SensorType type) {
  switch (type) {
    case v1::SENSOR_TYPE_CAMERA:
      return "camera";
    case v1::SENSOR_TYPE_LIDAR:
      return "lidar";
    case v1::SENSOR_TYPE_RADAR:
      return "radar";
    case v1::SENSOR_TYPE_IMU:
      return "imu";
    case v1::SENSOR_TYPE_GNSS:
      return "gnss";
    case v1::SENSOR_TYPE_UNSPECIFIED:
    default:
      return "unspecified";
  }
}

const char* WeatherName(v1::Weather weather) {
  switch (weather) {
    case v1::WEATHER_CLEAR:
      return "clear";
    case v1::WEATHER_CLOUDY:
      return "cloudy";
    case v1::WEATHER_RAIN:
      return "rain";
    case v1::WEATHER_FOG:
      return "fog";
    case v1::WEATHER_SNOW:
      return "snow";
    case v1::WEATHER_UNSPECIFIED:
    default:
      return "unspecified";
  }
}

std::string OrUnset(bool present, const std::string& value) {
  return present && !value.empty() ? value : "(unset)";
}

}  // namespace

std::string FormatSummary(const v1::ScenarioDocument& document,
                          const std::vector<std::filesystem::path>& sources) {
  std::ostringstream out;
  if (!sources.empty()) {
    out << "Resolved configuration\n";
    for (const std::filesystem::path& source : sources) {
      out << "  " << source.generic_string() << '\n';
    }
    out << '\n';
  }

  const v1::Scenario& scenario = document.scenario();
  std::unordered_map<std::string, const v1::Actor*> actors;
  std::unordered_map<std::string, const v1::Route*> routes;
  for (const v1::Actor& actor : scenario.actors()) {
    actors.emplace(std::string(actor.id()), &actor);
  }
  for (const v1::Route& route : scenario.routes()) {
    routes.emplace(std::string(route.id()), &route);
  }

  out << "Scenario";
  if (scenario.has_id() && !scenario.id().empty()) {
    out << ' ' << scenario.id();
  }
  out << '\n';
  out << "  Name: "
      << OrUnset(scenario.has_name(), std::string(scenario.name())) << '\n';
  if (scenario.has_description() && !scenario.description().empty()) {
    out << "  Description: " << scenario.description() << '\n';
  }
  out << "  Schema: "
      << OrUnset(document.has_schema_version(),
                 std::string(document.schema_version()))
      << '\n';
  out << "  Duration: "
      << (scenario.has_duration_s() ? FormatDouble(scenario.duration_s()) + " s"
                                   : "(unset)")
      << '\n';
  out << "  Timestep: "
      << (scenario.has_timestep_s()
              ? FormatDouble(scenario.timestep_s()) + " s"
              : "(unset)")
      << '\n';
  if (scenario.has_random_seed()) {
    out << "  Random seed: " << scenario.random_seed() << '\n';
  }

  out << "Environment\n";
  if (!scenario.has_environment()) {
    out << "  (unset)\n";
  } else {
    const v1::Environment& environment = scenario.environment();
    out << "  Map: "
        << OrUnset(environment.has_map_name(),
                   std::string(environment.map_name()))
        << '\n';
    if (environment.has_time_of_day_hours()) {
      out << "  Time of day: " << FormatDouble(environment.time_of_day_hours())
          << " h\n";
    }
    if (environment.has_weather()) {
      out << "  Weather: " << WeatherName(environment.weather()) << '\n';
    }
    if (environment.has_visibility_m()) {
      out << "  Visibility: " << FormatDouble(environment.visibility_m())
          << " m\n";
    }
    if (environment.has_precipitation_mm_per_h()) {
      out << "  Precipitation: "
          << FormatDouble(environment.precipitation_mm_per_h()) << " mm/h\n";
    }
    if (environment.has_temperature_c()) {
      out << "  Temperature: " << FormatDouble(environment.temperature_c())
          << " C\n";
    }
    if (environment.has_wind_speed_mps() ||
        environment.has_wind_direction_deg()) {
      out << "  Wind: " << FormatDouble(environment.wind_speed_mps())
          << " m/s from " << FormatDouble(environment.wind_direction_deg())
          << " deg\n";
    }
    if (environment.has_gravity_mps2()) {
      out << "  Gravity: " << FormatVec(environment.gravity_mps2())
          << " m/s^2\n";
    }
    if (environment.has_friction_coefficient()) {
      out << "  Friction coefficient: "
          << FormatDouble(environment.friction_coefficient()) << '\n';
    }
  }

  out << "Actors (" << scenario.actors_size() << ")\n";
  for (const v1::Actor& actor : scenario.actors()) {
    out << "  [" << actor.id() << "]";
    if (actor.has_name() && !actor.name().empty()) {
      out << ' ' << actor.name();
    }
    out << " ("
        << (actor.has_type() ? ActorTypeName(actor.type()) : "unspecified")
        << ")\n";
    if (actor.has_model() && !actor.model().empty()) {
      out << "    Model: " << actor.model() << '\n';
    }
    if (actor.has_pose()) {
      const v1::Pose& pose = actor.pose();
      out << "    Pose:";
      if (pose.has_position_m()) {
        out << " position " << FormatVec(pose.position_m()) << " m";
      }
      if (pose.has_heading_deg()) {
        out << ", heading " << FormatDouble(pose.heading_deg()) << " deg";
      }
      out << '\n';
    }
    if (actor.has_initial_speed_mps()) {
      out << "    Speed: " << FormatDouble(actor.initial_speed_mps())
          << " m/s\n";
    }
    if (actor.has_route_id() && !actor.route_id().empty()) {
      out << "    Route: " << actor.route_id();
      const auto found = routes.find(std::string(actor.route_id()));
      if (found == routes.end()) {
        out << " (unresolved)";
      } else if (found->second->has_name() && !found->second->name().empty()) {
        out << " (" << found->second->name() << ", "
            << found->second->waypoints_size() << " waypoints)";
      } else {
        out << " (" << found->second->waypoints_size() << " waypoints)";
      }
      out << '\n';
    }
  }

  out << "Routes (" << scenario.routes_size() << ")\n";
  for (const v1::Route& route : scenario.routes()) {
    out << "  [" << route.id() << "]";
    if (route.has_name() && !route.name().empty()) {
      out << ' ' << route.name();
    }
    out << '\n';
    if (route.has_loop()) {
      out << "    Loop: " << (route.loop() ? "true" : "false") << '\n';
    }
    int index = 1;
    for (const v1::Waypoint& waypoint : route.waypoints()) {
      out << "    " << index << ". ";
      if (waypoint.has_position_m()) {
        out << FormatVec(waypoint.position_m()) << " m";
      } else {
        out << "(no position)";
      }
      if (waypoint.has_speed_mps()) {
        out << " at " << FormatDouble(waypoint.speed_mps()) << " m/s";
      }
      if (waypoint.has_heading_deg()) {
        out << ", heading " << FormatDouble(waypoint.heading_deg()) << " deg";
      }
      out << '\n';
      ++index;
    }
  }

  out << "Sensor sets (" << scenario.sensor_sets_size() << ")\n";
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    out << "  [" << sensor_set.id() << "]";
    if (sensor_set.has_name() && !sensor_set.name().empty()) {
      out << ' ' << sensor_set.name();
    }
    out << '\n';
    if (sensor_set.has_attached_actor_id() &&
        !sensor_set.attached_actor_id().empty()) {
      out << "    Attached to: " << sensor_set.attached_actor_id();
      const auto found =
          actors.find(std::string(sensor_set.attached_actor_id()));
      if (found == actors.end()) {
        out << " (unresolved)";
      } else if (found->second->has_name() && !found->second->name().empty()) {
        out << " (" << found->second->name() << ")";
      }
      out << '\n';
    }
    for (const v1::Sensor& sensor : sensor_set.sensors()) {
      out << "    [" << sensor.id() << "]";
      if (sensor.has_name() && !sensor.name().empty()) {
        out << ' ' << sensor.name();
      }
      out << " ("
          << (sensor.has_type() ? SensorTypeName(sensor.type())
                                : "unspecified")
          << ")\n";
      if (sensor.has_mount_frame() || sensor.has_mount_offset_m()) {
        out << "      Mount:";
        if (sensor.has_mount_frame() && !sensor.mount_frame().empty()) {
          out << ' ' << sensor.mount_frame();
        }
        if (sensor.has_mount_offset_m()) {
          out << " offset " << FormatVec(sensor.mount_offset_m()) << " m";
        }
        out << '\n';
      }
      if (sensor.has_update_rate_hz()) {
        out << "      Rate: " << FormatDouble(sensor.update_rate_hz())
            << " Hz\n";
      }
      if (sensor.has_horizontal_fov_deg()) {
        out << "      FOV: " << FormatDouble(sensor.horizontal_fov_deg())
            << " deg\n";
      }
      if (sensor.has_range_m()) {
        out << "      Range: " << FormatDouble(sensor.range_m()) << " m\n";
      }
      if (sensor.has_resolution_x() || sensor.has_resolution_y()) {
        out << "      Resolution: "
            << (sensor.has_resolution_x() ? std::to_string(sensor.resolution_x())
                                         : "?")
            << " x "
            << (sensor.has_resolution_y() ? std::to_string(sensor.resolution_y())
                                         : "?")
            << '\n';
      }
      if (sensor.has_channels()) {
        out << "      Channels: " << sensor.channels() << '\n';
      }
    }
  }

  return out.str();
}

}  // namespace simconfig
