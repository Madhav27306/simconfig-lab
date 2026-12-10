#include "simconfig/loader.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#ifndef SIMCONFIG_SAMPLES_DIR
#error "SIMCONFIG_SAMPLES_DIR is not set"
#endif

namespace {

const std::filesystem::path kSamples{SIMCONFIG_SAMPLES_DIR};

class TempDir {
 public:
  TempDir() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::mt19937_64 rng{std::random_device{}()};
    path_ = std::filesystem::temp_directory_path() / "simconfig-tests" /
            (std::to_string(stamp) + "-" + std::to_string(rng()));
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

const simconfig::v1::Actor* FindActor(const simconfig::v1::Scenario& scenario,
                                      const std::string& id) {
  for (const simconfig::v1::Actor& actor : scenario.actors()) {
    if (actor.id() == id) {
      return &actor;
    }
  }
  return nullptr;
}

}  // namespace

TEST(LoadFile, BaseSampleIsValid) {
  const simconfig::LoadResult result =
      simconfig::LoadFile(kSamples / "base.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  EXPECT_FALSE(result.document.has_extends());
  ASSERT_EQ(result.sources.size(), 1u);
  EXPECT_EQ(result.sources[0].filename(), "base.textproto");

  const simconfig::v1::Scenario& scenario = result.document.scenario();
  EXPECT_EQ(scenario.id(), "base_urban");
  EXPECT_EQ(scenario.environment().weather(), simconfig::v1::WEATHER_CLEAR);
  EXPECT_EQ(scenario.actors_size(), 1);
  EXPECT_EQ(scenario.routes_size(), 1);
  EXPECT_EQ(scenario.sensor_sets_size(), 1);
  EXPECT_EQ(scenario.sensor_sets(0).sensors_size(), 4);
}

TEST(LoadFile, ScenarioResolvesOntoBase) {
  const simconfig::LoadResult result =
      simconfig::LoadFile(kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  EXPECT_FALSE(result.document.has_extends());
  ASSERT_EQ(result.sources.size(), 2u);
  EXPECT_EQ(result.sources[0].filename(), "base.textproto");
  EXPECT_EQ(result.sources[1].filename(), "urban_cut_in.textproto");

  const simconfig::v1::Scenario& scenario = result.document.scenario();
  EXPECT_EQ(scenario.id(), "urban_cut_in");
  EXPECT_EQ(scenario.name(), "Urban cut-in");
  EXPECT_DOUBLE_EQ(scenario.duration_s(), 18.0);
  EXPECT_DOUBLE_EQ(scenario.timestep_s(), 0.05);
  EXPECT_EQ(scenario.random_seed(), 1u);
  EXPECT_EQ(scenario.environment().map_name(), "synthetic_grid");
  EXPECT_EQ(scenario.environment().weather(), simconfig::v1::WEATHER_RAIN);
  EXPECT_DOUBLE_EQ(scenario.environment().visibility_m(), 250.0);
  EXPECT_DOUBLE_EQ(scenario.environment().friction_coefficient(), 0.6);
  EXPECT_DOUBLE_EQ(scenario.environment().gravity_mps2().z(), -9.81);

  ASSERT_EQ(scenario.actors_size(), 2);
  const simconfig::v1::Actor* ego = FindActor(scenario, "ego");
  ASSERT_NE(ego, nullptr);
  EXPECT_EQ(ego->model(), "sedan_default");
  EXPECT_DOUBLE_EQ(ego->initial_speed_mps(), 10.0);
  EXPECT_EQ(ego->route_id(), "ego_lane");
  EXPECT_DOUBLE_EQ(ego->pose().position_m().y(), -1.75);

  const simconfig::v1::Actor* cut_in = FindActor(scenario, "cut_in");
  ASSERT_NE(cut_in, nullptr);
  EXPECT_EQ(cut_in->model(), "suv");
  EXPECT_EQ(cut_in->route_id(), "cut_in_path");

  ASSERT_EQ(scenario.routes_size(), 2);
  EXPECT_EQ(scenario.routes(0).id(), "ego_lane");
  EXPECT_EQ(scenario.routes(0).waypoints_size(), 3);
  EXPECT_EQ(scenario.routes(1).id(), "cut_in_path");
  EXPECT_EQ(scenario.sensor_sets_size(), 1);
  EXPECT_EQ(scenario.sensor_sets(0).attached_actor_id(), "ego");
  EXPECT_EQ(scenario.sensor_sets(0).sensors_size(), 4);
}

TEST(LoadFile, MissingFileFails) {
  const simconfig::LoadResult result =
      simconfig::LoadFile(kSamples / "missing.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("not a file"), std::string::npos);
}

TEST(LoadFile, JsonDocumentLoads) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "night.json";
  ASSERT_TRUE(WriteFile(path, R"({
    "schemaVersion": "1",
    "scenario": {
      "id": "json_night",
      "name": "JSON night",
      "durationS": 5,
      "timestepS": 0.1,
      "environment": {
        "mapName": "grid",
        "weather": "WEATHER_FOG"
      },
      "actors": [
        {"id": "walker", "type": "ACTOR_TYPE_PEDESTRIAN", "name": "Walker"}
      ]
    }
  })"));

  const simconfig::LoadResult result = simconfig::LoadFile(path);
  ASSERT_TRUE(result.ok()) << result.message();
  EXPECT_EQ(result.document.scenario().id(), "json_night");
  EXPECT_EQ(result.document.scenario().environment().weather(),
            simconfig::v1::WEATHER_FOG);
  EXPECT_EQ(result.document.scenario().actors(0).type(),
            simconfig::v1::ACTOR_TYPE_PEDESTRIAN);
}

TEST(LoadFile, JsonOverlayExtendsTextprotoBase) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "base"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment { map_name: "grid" weather: WEATHER_CLEAR }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE model: "sedan" initial_speed_mps: 3 }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "overlay.json", R"({
    "extends": "base.textproto",
    "scenario": {
      "id": "overlay",
      "name": "Overlay",
      "environment": {"weather": "WEATHER_SNOW"},
      "actors": [{"id": "ego", "initialSpeedMps": 4}]
    }
  })"));

  const simconfig::LoadResult result =
      simconfig::LoadFile(dir.path() / "overlay.json");
  ASSERT_TRUE(result.ok()) << result.message();
  const simconfig::v1::Scenario& scenario = result.document.scenario();
  EXPECT_EQ(scenario.id(), "overlay");
  EXPECT_DOUBLE_EQ(scenario.duration_s(), 10.0);
  EXPECT_EQ(scenario.environment().map_name(), "grid");
  EXPECT_EQ(scenario.environment().weather(), simconfig::v1::WEATHER_SNOW);
  EXPECT_EQ(scenario.actors(0).model(), "sedan");
  EXPECT_DOUBLE_EQ(scenario.actors(0).initial_speed_mps(), 4.0);
}

TEST(LoadFile, RejectsUnknownRoute) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "bad_route.textproto";
  ASSERT_TRUE(WriteFile(path, R"(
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

  const simconfig::LoadResult result = simconfig::LoadFile(path);
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("unknown route \"missing\""),
            std::string::npos);
}

TEST(LoadFile, RejectsExtendsCycle) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "a.textproto", R"(
schema_version: "1"
extends: "b.textproto"
scenario { id: "a" name: "A" duration_s: 1 timestep_s: 0.1 environment { map_name: "m" } }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "b.textproto", R"(
extends: "a.textproto"
scenario {}
)"));

  const simconfig::LoadResult result =
      simconfig::LoadFile(dir.path() / "a.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("extends cycle"), std::string::npos);
}

TEST(LoadFile, RejectsDuplicateActorId) {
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

  const simconfig::LoadResult result = simconfig::LoadFile(path);
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("duplicate actor id \"ego\""),
            std::string::npos);
}

TEST(LoadFile, RejectsInvalidTextproto) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "broken.textproto";
  ASSERT_TRUE(WriteFile(path, "scenario { this is not valid\n"));
  const simconfig::LoadResult result = simconfig::LoadFile(path);
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("broken.textproto"), std::string::npos);
}

TEST(LoadFile, RejectsUnsupportedSchemaVersion) {
  TempDir dir;
  const std::filesystem::path path = dir.path() / "future.textproto";
  ASSERT_TRUE(WriteFile(path, R"(
schema_version: "99"
scenario {
  id: "future"
  name: "Future"
  duration_s: 1
  timestep_s: 0.1
  environment { map_name: "grid" }
}
)"));
  const simconfig::LoadResult result = simconfig::LoadFile(path);
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("unsupported schema_version"),
            std::string::npos);
}
