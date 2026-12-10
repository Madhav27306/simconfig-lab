#include "simconfig/layers.hpp"
#include "simconfig/loader.hpp"
#include "simconfig/validate.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <sys/wait.h>

#ifndef SIMCONFIG_SAMPLES_DIR
#error "SIMCONFIG_SAMPLES_DIR is not set"
#endif
#ifndef SIMCONFIG_SIMCFG
#error "SIMCONFIG_SIMCFG is not set"
#endif

namespace {

const std::filesystem::path kSamples{SIMCONFIG_SAMPLES_DIR};

class TempDir {
 public:
  TempDir() {
    path_ = std::filesystem::temp_directory_path() / "simconfig-validate" /
            std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(path_);
  }

  ~TempDir() {
    std::error_code error;
    std::filesystem::remove_all(path_, error);
  }

  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

bool WriteFile(const std::filesystem::path& path, std::string_view content) {
  std::ofstream output(path);
  if (!output) {
    ADD_FAILURE() << "failed to write " << path;
    return false;
  }
  output << content;
  return static_cast<bool>(output);
}

std::string ReadAll(const std::filesystem::path& path) {
  std::ifstream input(path);
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

std::string Quote(const std::filesystem::path& path) {
  return "\"" + path.string() + "\"";
}

void ExpectExact(const simconfig::ValidationResult& result,
                 const std::vector<std::string>& expected) {
  EXPECT_EQ(result.ok(), expected.empty());
  EXPECT_EQ(result.errors, expected) << result.message();
  ASSERT_EQ(result.diagnostics.size(), expected.size());
  for (std::size_t i = 0; i < expected.size(); ++i) {
    EXPECT_EQ(result.diagnostics[i].message(), expected[i]);
    EXPECT_EQ(result.diagnostics[i].code + ": " + result.diagnostics[i].detail,
              expected[i]);
  }
}

struct Proc {
  int code = -1;
  std::string out;
  std::string err;
};

Proc RunSimcfg(const std::filesystem::path& dir, const std::string& args) {
  const std::filesystem::path out_path = dir / "stdout.txt";
  const std::filesystem::path err_path = dir / "stderr.txt";
  std::filesystem::remove(out_path);
  std::filesystem::remove(err_path);
  const std::string command = std::string("\"") + SIMCONFIG_SIMCFG + "\" " +
                              args + " >\"" + out_path.string() + "\" 2>\"" +
                              err_path.string() + "\"";
  Proc proc;
  const int status = std::system(command.c_str());
  if (status >= 0 && WIFEXITED(status)) {
    proc.code = WEXITSTATUS(status);
  }
  proc.out = ReadAll(out_path);
  proc.err = ReadAll(err_path);
  return proc;
}

const char* kValidBoundary = R"(
schema_version: "1"
scenario {
  id: "bounds"
  name: "Bounds"
  duration_s: 86400
  timestep_s: 86400
  environment {
    map_name: "grid"
    time_of_day_hours: 0
    weather: WEATHER_CLEAR
    visibility_m: 200000
    precipitation_mm_per_h: 0
    temperature_c: -80
    wind_speed_mps: 0
    wind_direction_deg: 0
    friction_coefficient: 2
    gravity_mps2 { x: -5 y: 5 z: -20 }
  }
  actors {
    id: "ego"
    type: ACTOR_TYPE_VEHICLE
    pose { heading_deg: -180 }
    initial_speed_mps: 0
    route_id: "lane"
  }
  routes {
    id: "lane"
    waypoints {
      position_m { x: 0 y: 0 z: 0 }
      speed_mps: 200
      heading_deg: 180
    }
    waypoints { position_m { x: 1 y: 0 z: 0 } }
  }
  sensor_sets {
    id: "rig"
    attached_actor_id: "ego"
    sensors {
      id: "cam"
      type: SENSOR_TYPE_CAMERA
      update_rate_hz: 1000
      horizontal_fov_deg: 360
      range_m: 5000
      resolution_x: 1
      resolution_y: 8192
    }
    sensors {
      id: "lidar"
      type: SENSOR_TYPE_LIDAR
      update_rate_hz: 1
      range_m: 1
      channels: 256
    }
    sensors {
      id: "radar"
      type: SENSOR_TYPE_RADAR
      horizontal_fov_deg: 20
      range_m: 80
    }
  }
}
)";

}  // namespace

TEST(ValidateFile, AcceptsCheckedInSamples) {
  const simconfig::ValidationResult base =
      simconfig::ValidateFile(kSamples / "base.textproto");
  ExpectExact(base, {});
  const simconfig::ValidationResult scenario =
      simconfig::ValidateFile(kSamples / "urban_cut_in.textproto");
  ExpectExact(scenario, {});
}

TEST(ValidateLayers, AcceptsSampleStackIncludingSpeedOverride) {
  const simconfig::ValidationResult result = simconfig::ValidateLayers(
      kSamples / "base.textproto", kSamples / "urban_cut_in.textproto",
      kSamples / "local.textproto");
  ExpectExact(result, {});
  EXPECT_DOUBLE_EQ(simconfig::ResolveLayers(kSamples / "base.textproto",
                                            kSamples / "urban_cut_in.textproto",
                                            kSamples / "local.textproto")
                       .document.scenario()
                       .actors(0)
                       .initial_speed_mps(),
                   6.0);
}

TEST(ValidateFile, AcceptsInclusiveRangeBoundaries) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "bounds.textproto";
  ASSERT_TRUE(WriteFile(path, kValidBoundary));
  ExpectExact(simconfig::ValidateFile(path), {});
}

TEST(ValidateDocument, ReportsStableMultiErrorOrder) {
  simconfig::v1::ScenarioDocument document;
  document.set_schema_version("1");
  simconfig::v1::Scenario* scenario = document.mutable_scenario();
  scenario->set_id("s");
  scenario->set_name("n");
  scenario->set_duration_s(1);
  scenario->set_timestep_s(2);
  scenario->mutable_environment()->set_map_name("grid");
  scenario->mutable_environment()->set_weather(simconfig::v1::WEATHER_CLEAR);
  scenario->mutable_environment()->set_precipitation_mm_per_h(3);
  simconfig::v1::Actor* actor = scenario->add_actors();
  actor->set_id("ego");
  actor->set_type(simconfig::v1::ACTOR_TYPE_VEHICLE);
  actor->set_route_id("nope");

  const simconfig::ValidationResult result =
      simconfig::ValidateDocument(document);
  const std::vector<std::string> expected = {
      "range.timestep: scenario.timestep_s must not exceed duration_s",
      "semantic.weather: weather clear is incompatible with precipitation_mm_per_h 3",
      "ref.unknown_route: actor \"ego\" references unknown route \"nope\"",
  };
  ExpectExact(result, expected);
  EXPECT_EQ(result.diagnostics[0].code, "range.timestep");
  EXPECT_EQ(result.diagnostics[0].detail,
            "scenario.timestep_s must not exceed duration_s");
  EXPECT_EQ(result.message(),
            expected[0] + "\n" + expected[1] + "\n" + expected[2]);
}

TEST(ValidateFile, ReportsRangeReferenceAndSensorErrorsInOrder) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "edge.textproto";
  ASSERT_TRUE(WriteFile(path, R"(
schema_version: "1"
scenario {
  id: "edge"
  name: "Edge"
  duration_s: 10
  timestep_s: 0.1
  environment {
    map_name: "grid"
    time_of_day_hours: 24
    weather: WEATHER_CLEAR
    visibility_m: -1
    precipitation_mm_per_h: 501
    temperature_c: 61
    wind_speed_mps: 151
    wind_direction_deg: 360
    friction_coefficient: 3
    gravity_mps2 { x: 6 y: -6 z: 1 }
  }
  actors {
    id: "ego"
    type: ACTOR_TYPE_VEHICLE
    pose { heading_deg: 181 }
    initial_speed_mps: 201
    route_id: "nope"
  }
  routes {
    id: "lane"
    waypoints { speed_mps: 201 }
  }
  sensor_sets {
    id: "rig"
    attached_actor_id: "ghost"
    sensors {
      id: "cam"
      type: SENSOR_TYPE_CAMERA
      update_rate_hz: 0
      horizontal_fov_deg: 361
      range_m: 0
      resolution_x: 0
      resolution_y: 9000
      channels: 0
    }
  }
}
)"));

  ExpectExact(simconfig::ValidateFile(path),
              {
                  "range.time_of_day: environment.time_of_day_hours must be in [0, 24)",
                  "range.visibility: environment.visibility_m must be in [0, 200000]",
                  "range.precipitation: environment.precipitation_mm_per_h must be in [0, 500]",
                  "range.temperature: environment.temperature_c must be in [-80, 60]",
                  "range.wind_speed: environment.wind_speed_mps must be in [0, 150]",
                  "range.wind_direction: environment.wind_direction_deg must be in [0, 360)",
                  "range.friction: environment.friction_coefficient must be in [0, 2]",
                  "range.gravity: environment.gravity_mps2.x must be in [-5, 5]",
                  "range.gravity: environment.gravity_mps2.y must be in [-5, 5]",
                  "range.gravity: environment.gravity_mps2.z must be in [-20, 0]",
                  "semantic.weather: weather clear is incompatible with precipitation_mm_per_h 501",
                  "range.speed: actor \"ego\" initial_speed_mps must be in [0, 200]",
                  "range.heading: actor \"ego\" heading_deg must be in [-180, 180]",
                  "schema.waypoints: route \"lane\" needs at least 2 waypoints",
                  "schema.waypoint: route \"lane\" waypoint 1 is missing position_m",
                  "range.speed: route \"lane\" waypoint 1 speed_mps must be in [0, 200]",
                  "ref.unknown_route: actor \"ego\" references unknown route \"nope\"",
                  "ref.unknown_actor: sensor set \"rig\" references unknown actor \"ghost\"",
                  "range.update_rate: sensor \"cam\" update_rate_hz must be in (0, 1000]",
                  "range.fov: sensor \"cam\" horizontal_fov_deg must be in (0, 360]",
                  "range.sensor_range: sensor \"cam\" range_m must be in (0, 5000]",
                  "range.resolution: sensor \"cam\" resolution_x must be in [1, 8192]",
                  "range.resolution: sensor \"cam\" resolution_y must be in [1, 8192]",
                  "range.channels: sensor \"cam\" channels must be in [1, 256]",
                  "semantic.sensor_field: sensor \"cam\" field channels is incompatible with type camera",
              });
}

TEST(ValidateDocument, ReportsSchemaGaps) {
  simconfig::v1::ScenarioDocument empty;
  ExpectExact(simconfig::ValidateDocument(empty),
              {"schema.version: schema_version is required",
               "schema.required: scenario is required"});

  simconfig::v1::ScenarioDocument document;
  document.set_schema_version("1");
  simconfig::v1::Scenario* scenario = document.mutable_scenario();
  scenario->set_duration_s(0);
  scenario->set_timestep_s(0);
  scenario->add_actors()->set_type(simconfig::v1::ACTOR_TYPE_VEHICLE);
  simconfig::v1::Route* route = scenario->add_routes();
  route->set_id("lane");
  route->add_waypoints()->mutable_position_m()->set_x(0);
  route->add_waypoints()->mutable_position_m()->set_x(1);
  scenario->add_routes()->set_id("lane");
  simconfig::v1::SensorSet* sensor_set = scenario->add_sensor_sets();
  sensor_set->set_id("rig");
  sensor_set->add_sensors()->set_id("cam");
  simconfig::v1::Sensor* duplicate = sensor_set->add_sensors();
  duplicate->set_id("cam");
  duplicate->set_type(simconfig::v1::SENSOR_TYPE_CAMERA);
  scenario->add_sensor_sets()->set_id("rig");

  ExpectExact(
      simconfig::ValidateDocument(document),
      {
          "schema.required: scenario.id is required",
          "schema.required: scenario.name is required",
          "range.duration: scenario.duration_s must be positive",
          "range.timestep: scenario.timestep_s must be positive",
          "schema.required: environment.map_name is required",
          "schema.missing_id: actor is missing id",
          "schema.duplicate_route: duplicate route id \"lane\"",
          "schema.waypoints: route \"lane\" needs at least 2 waypoints",
          "schema.sensor_type: sensor \"cam\" type is required",
          "schema.duplicate_sensor: sensor set \"rig\" has duplicate sensor id \"cam\"",
          "schema.duplicate_sensor_set: duplicate sensor set id \"rig\"",
      });
}

TEST(ValidateDocument, ReportsWeatherAndSensorFieldConflicts) {
  simconfig::v1::ScenarioDocument rain;
  rain.set_schema_version("1");
  simconfig::v1::Scenario* scenario = rain.mutable_scenario();
  scenario->set_id("s");
  scenario->set_name("n");
  scenario->set_duration_s(1);
  scenario->set_timestep_s(0.1);
  scenario->mutable_environment()->set_map_name("grid");
  scenario->mutable_environment()->set_weather(simconfig::v1::WEATHER_RAIN);
  scenario->mutable_environment()->set_precipitation_mm_per_h(0);
  ExpectExact(simconfig::ValidateDocument(rain),
              {"semantic.weather: weather rain requires precipitation_mm_per_h > 0"});

  simconfig::v1::ScenarioDocument snow = rain;
  snow.mutable_scenario()->mutable_environment()->set_weather(
      simconfig::v1::WEATHER_SNOW);
  ExpectExact(simconfig::ValidateDocument(snow),
              {"semantic.weather: weather snow requires precipitation_mm_per_h > 0"});

  simconfig::v1::ScenarioDocument fog = rain;
  fog.mutable_scenario()->mutable_environment()->set_weather(
      simconfig::v1::WEATHER_FOG);
  fog.mutable_scenario()->mutable_environment()->set_precipitation_mm_per_h(4);
  ExpectExact(simconfig::ValidateDocument(fog),
              {"semantic.weather: weather fog is incompatible with precipitation_mm_per_h 4"});

  simconfig::v1::ScenarioDocument unnamed = rain;
  unnamed.mutable_scenario()->mutable_environment()->clear_weather();
  unnamed.mutable_scenario()->mutable_environment()->set_precipitation_mm_per_h(2);
  ExpectExact(
      simconfig::ValidateDocument(unnamed),
      {"semantic.weather: weather unspecified is incompatible with precipitation_mm_per_h 2"});

  simconfig::v1::ScenarioDocument lidar = rain;
  lidar.mutable_scenario()->mutable_environment()->set_weather(
      simconfig::v1::WEATHER_CLEAR);
  lidar.mutable_scenario()->mutable_environment()->set_precipitation_mm_per_h(0);
  simconfig::v1::Sensor* sensor =
      lidar.mutable_scenario()->add_sensor_sets()->add_sensors();
  lidar.mutable_scenario()->mutable_sensor_sets(0)->set_id("rig");
  sensor->set_id("roof_lidar");
  sensor->set_type(simconfig::v1::SENSOR_TYPE_LIDAR);
  sensor->set_horizontal_fov_deg(90);
  sensor->set_resolution_x(64);
  sensor->set_resolution_y(1);
  sensor->set_channels(16);
  sensor->set_range_m(30);
  ExpectExact(
      simconfig::ValidateDocument(lidar),
      {
          "semantic.sensor_field: sensor \"roof_lidar\" field horizontal_fov_deg is incompatible with type lidar",
          "semantic.sensor_field: sensor \"roof_lidar\" field resolution_x is incompatible with type lidar",
          "semantic.sensor_field: sensor \"roof_lidar\" field resolution_y is incompatible with type lidar",
      });

  simconfig::v1::ScenarioDocument imu = rain;
  imu.mutable_scenario()->mutable_environment()->set_weather(
      simconfig::v1::WEATHER_CLEAR);
  imu.mutable_scenario()->mutable_environment()->clear_precipitation_mm_per_h();
  simconfig::v1::Sensor* imu_sensor =
      imu.mutable_scenario()->add_sensor_sets()->add_sensors();
  imu.mutable_scenario()->mutable_sensor_sets(0)->set_id("rig");
  imu_sensor->set_id("imu");
  imu_sensor->set_type(simconfig::v1::SENSOR_TYPE_IMU);
  imu_sensor->set_range_m(10);
  ExpectExact(simconfig::ValidateDocument(imu),
              {"semantic.sensor_field: sensor \"imu\" field range_m is incompatible with type imu"});

  simconfig::v1::ScenarioDocument radar = imu;
  simconfig::v1::Sensor* radar_sensor =
      radar.mutable_scenario()->mutable_sensor_sets(0)->mutable_sensors(0);
  radar_sensor->set_id("radar");
  radar_sensor->set_type(simconfig::v1::SENSOR_TYPE_RADAR);
  radar_sensor->clear_range_m();
  radar_sensor->set_resolution_x(10);
  ExpectExact(
      simconfig::ValidateDocument(radar),
      {"semantic.sensor_field: sensor \"radar\" field resolution_x is incompatible with type radar"});
}

TEST(ValidateDocument, AllowsRainAndSnowWhenPrecipitationIsUnset) {
  simconfig::v1::ScenarioDocument document;
  document.set_schema_version("1");
  simconfig::v1::Scenario* scenario = document.mutable_scenario();
  scenario->set_id("s");
  scenario->set_name("n");
  scenario->set_duration_s(1);
  scenario->set_timestep_s(1);
  scenario->mutable_environment()->set_map_name("grid");
  scenario->mutable_environment()->set_weather(simconfig::v1::WEATHER_RAIN);
  ExpectExact(simconfig::ValidateDocument(document), {});
  scenario->mutable_environment()->set_weather(simconfig::v1::WEATHER_SNOW);
  ExpectExact(simconfig::ValidateDocument(document), {});
}

TEST(ValidateFile, ReportsTypeChangesAcrossExtends) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" weather: WEATHER_CLEAR precipitation_mm_per_h: 0 }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE route_id: "lane" }
  routes {
    id: "lane"
    waypoints { position_m { x: 0 y: 0 z: 0 } }
    waypoints { position_m { x: 1 y: 0 z: 0 } }
  }
  sensor_sets {
    id: "ego_rig"
    attached_actor_id: "ego"
    sensors { id: "front_camera" type: SENSOR_TYPE_CAMERA range_m: 10 }
  }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
schema_version: "1"
extends: "base.textproto"
scenario {
  actors { id: "ego" type: ACTOR_TYPE_PEDESTRIAN }
  sensor_sets {
    id: "ego_rig"
    sensors { id: "front_camera" type: SENSOR_TYPE_LIDAR }
  }
}
)"));

  ExpectExact(
      simconfig::ValidateFile(dir.path() / "scenario.textproto"),
      {
          "conflict.type: actor \"ego\" type changed from vehicle in \"base.textproto\" to pedestrian in \"scenario.textproto\"",
          "conflict.type: sensor \"front_camera\" in set \"ego_rig\" type changed from camera in \"base.textproto\" to lidar in \"scenario.textproto\"",
      });
}

TEST(ValidateFile, SpeedOverrideAndRestatedTypeAreNotConflicts) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" weather: WEATHER_CLEAR precipitation_mm_per_h: 0 }
  actors {
    id: "ego"
    type: ACTOR_TYPE_VEHICLE
    initial_speed_mps: 8
    route_id: "lane"
  }
  routes {
    id: "lane"
    waypoints { position_m { x: 0 y: 0 z: 0 } }
    waypoints { position_m { x: 1 y: 0 z: 0 } }
  }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
schema_version: "1"
extends: "base.textproto"
scenario {
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE initial_speed_mps: 6 }
}
)"));
  ExpectExact(simconfig::ValidateFile(dir.path() / "scenario.textproto"), {});
}

TEST(ValidateFile, TypeConflictCitesTheFileThatSetTheOriginalType) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "a.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "A"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "b.textproto", R"(
schema_version: "1"
extends: "a.textproto"
scenario { name: "B" }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "c.textproto", R"(
schema_version: "1"
extends: "b.textproto"
scenario { actors { id: "ego" type: ACTOR_TYPE_PEDESTRIAN } }
)"));

  ExpectExact(
      simconfig::ValidateFile(dir.path() / "c.textproto"),
      {"conflict.type: actor \"ego\" type changed from vehicle in \"a.textproto\" to pedestrian in \"c.textproto\""});
}

TEST(ValidateFile, RainOverExplicitZeroPrecipitationConflicts) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" weather: WEATHER_CLEAR precipitation_mm_per_h: 0 }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
schema_version: "1"
extends: "base.textproto"
scenario { environment { weather: WEATHER_RAIN } }
)"));
  ExpectExact(
      simconfig::ValidateFile(dir.path() / "scenario.textproto"),
      {"semantic.weather: weather rain requires precipitation_mm_per_h > 0"});
}

TEST(ValidateFile, EmptyRouteReferenceClearsWithoutADanglingRef) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE route_id: "lane" }
  routes {
    id: "lane"
    waypoints { position_m { x: 0 y: 0 z: 0 } }
    waypoints { position_m { x: 1 y: 0 z: 0 } }
  }
  sensor_sets { id: "rig" attached_actor_id: "ego" }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
schema_version: "1"
extends: "base.textproto"
scenario {
  actors { id: "ego" route_id: "" }
  sensor_sets { id: "rig" attached_actor_id: "" }
}
)"));
  const simconfig::ValidationResult result =
      simconfig::ValidateFile(dir.path() / "scenario.textproto");
  ExpectExact(result, {});
  EXPECT_EQ(result.errors.size(), 0u);
  const simconfig::LoadResult loaded =
      simconfig::LoadFile(dir.path() / "scenario.textproto");
  ASSERT_TRUE(loaded.ok()) << loaded.message();
  EXPECT_TRUE(loaded.document.scenario().actors(0).route_id().empty());
  EXPECT_TRUE(
      loaded.document.scenario().sensor_sets(0).attached_actor_id().empty());
}

TEST(ValidateLayers, ReportsLocalTypeConflictAfterSchemaChecks) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 1
  timestep_s: 2
  environment { map_name: "grid" weather: WEATHER_CLEAR precipitation_mm_per_h: 0 }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
scenario { name: "Scenario" }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "local.textproto", R"(
scenario { actors { id: "ego" type: ACTOR_TYPE_CYCLIST } }
)"));

  ExpectExact(
      simconfig::ValidateLayers(dir.path() / "base.textproto",
                                dir.path() / "scenario.textproto",
                                dir.path() / "local.textproto"),
      {"range.timestep: scenario.timestep_s must not exceed duration_s",
       "conflict.type: actor \"ego\" type changed from vehicle in \"base.textproto\" to cyclist in \"local.textproto\""});
}

TEST(ValidateCli, ValidSampleExitsZeroAndInvalidConfigExitsOne) {
  TempDir dir;
  const Proc valid = RunSimcfg(
      dir.path(), "validate " + Quote(kSamples / "urban_cut_in.textproto"));
  EXPECT_EQ(valid.code, 0) << valid.err;
  EXPECT_EQ(valid.out, "valid\n");
  EXPECT_TRUE(valid.err.empty()) << valid.err;

  const Proc stacked = RunSimcfg(
      dir.path(), "validate --base " + Quote(kSamples / "base.textproto") +
               " --scenario " + Quote(kSamples / "urban_cut_in.textproto") +
               " --local " + Quote(kSamples / "local.textproto"));
  EXPECT_EQ(stacked.code, 0) << stacked.err;
  EXPECT_EQ(stacked.out, "valid\n");

  ASSERT_TRUE(WriteFile(dir.path() / "bad.textproto", R"(
schema_version: "1"
scenario {
  id: "bad"
  name: "Bad route"
  duration_s: 1
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE route_id: "missing" }
  routes {
    id: "other"
    waypoints { position_m { x: 0 y: 0 z: 0 } }
    waypoints { position_m { x: 1 y: 0 z: 0 } }
  }
}
)"));
  const Proc invalid =
      RunSimcfg(dir.path(), "validate " + Quote(dir.path() / "bad.textproto"));
  EXPECT_EQ(invalid.code, 1);
  EXPECT_EQ(invalid.out, "");
  EXPECT_EQ(invalid.err,
            "ref.unknown_route: actor \"ego\" references unknown route \"missing\"\n");

  const Proc usage = RunSimcfg(dir.path(), "validate");
  EXPECT_EQ(usage.code, 2);
  EXPECT_NE(usage.err.find("Usage:"), std::string::npos);
}

TEST(ValidateCli, LocalTypeConflictExitsNonZero) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
schema_version: "1"
scenario { name: "Scenario" }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "local.textproto", R"(
scenario { actors { id: "ego" type: ACTOR_TYPE_PEDESTRIAN } }
)"));
  const Proc proc = RunSimcfg(
      dir.path(), "validate --base " + Quote(dir.path() / "base.textproto") +
               " --scenario " + Quote(dir.path() / "scenario.textproto") +
               " --local " + Quote(dir.path() / "local.textproto"));
  EXPECT_EQ(proc.code, 1);
  EXPECT_EQ(proc.err,
            "conflict.type: actor \"ego\" type changed from vehicle in \"base.textproto\" to pedestrian in \"local.textproto\"\n");
}

TEST(ValidateFile, DuplicateActorStaysAPerFileError) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "dup.textproto";
  ASSERT_TRUE(WriteFile(path, R"(
schema_version: "1"
scenario {
  id: "dup"
  name: "Dup"
  duration_s: 1
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE }
  actors { id: "ego" type: ACTOR_TYPE_PEDESTRIAN }
}
)"));
  const simconfig::ValidationResult result = simconfig::ValidateFile(path);
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("duplicate actor id \"ego\""),
            std::string::npos);
  EXPECT_EQ(result.message().find("schema.duplicate_actor"), std::string::npos);
}

TEST(ValidateDocument, ReportsActorTypeAndHeadingOnRoute) {
  simconfig::v1::ScenarioDocument document;
  document.set_schema_version("99");
  simconfig::v1::Scenario* scenario = document.mutable_scenario();
  scenario->set_id("s");
  scenario->set_name("n");
  scenario->set_duration_s(90000);
  scenario->set_timestep_s(0.1);
  scenario->mutable_environment()->set_map_name("grid");
  simconfig::v1::Actor* actor = scenario->add_actors();
  actor->set_id("ego");
  simconfig::v1::Route* route = scenario->add_routes();
  route->set_id("lane");
  simconfig::v1::Waypoint* first = route->add_waypoints();
  first->mutable_position_m()->set_x(0);
  first->set_heading_deg(-181);
  simconfig::v1::Waypoint* second = route->add_waypoints();
  second->mutable_position_m()->set_x(1);
  second->set_heading_deg(0);
  ExpectExact(
      simconfig::ValidateDocument(document),
      {"schema.version: unsupported schema_version \"99\" (expected \"1\")",
       "range.duration: scenario.duration_s must be <= 86400",
       "schema.actor_type: actor \"ego\" type is required",
       "range.heading: route \"lane\" waypoint 1 heading_deg must be in [-180, 180]"});
}
