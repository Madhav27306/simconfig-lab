#include "simconfig/layers.hpp"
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
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    std::mt19937_64 rng{std::random_device{}()};
    path_ = std::filesystem::temp_directory_path() / "simconfig-layers" /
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

const simconfig::FieldProvenance* Find(const simconfig::LayeredResult& result,
                                       const std::string& path) {
  for (const simconfig::FieldProvenance& field : result.fields) {
    if (field.path == path) {
      return &field;
    }
  }
  return nullptr;
}

void ExpectOrigin(const simconfig::LayeredResult& result, const std::string& path,
                  const std::string& value, simconfig::ConfigLayer layer,
                  const std::string& filename) {
  const simconfig::FieldProvenance* field = Find(result, path);
  ASSERT_NE(field, nullptr) << path << "\n" << result.message();
  EXPECT_EQ(field->value, value) << path;
  EXPECT_EQ(field->layer, layer) << path;
  EXPECT_EQ(field->source.filename(), filename) << path;
}

}  // namespace

TEST(ResolveScenario, SampleMatchesExtendsLoad) {
  const simconfig::LayeredResult layered =
      simconfig::ResolveScenario(kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(layered.ok()) << layered.message();
  const simconfig::LoadResult loaded =
      simconfig::LoadFile(kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(loaded.ok()) << loaded.message();
  EXPECT_EQ(layered.document.SerializeAsString(),
            loaded.document.SerializeAsString());
  ASSERT_EQ(layered.applied.size(), 2u);
  EXPECT_EQ(layered.applied[0].layer, simconfig::ConfigLayer::kBase);
  EXPECT_EQ(layered.applied[0].path.filename(), "base.textproto");
  EXPECT_EQ(layered.applied[1].layer, simconfig::ConfigLayer::kScenario);
  EXPECT_EQ(layered.applied[1].path.filename(), "urban_cut_in.textproto");
}

TEST(ResolveScenario, SampleProvenanceSplitsBaseAndScenario) {
  const simconfig::LayeredResult result =
      simconfig::ResolveScenario(kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(result.ok()) << result.message();

  ExpectOrigin(result, "scenario.environment.map_name", "\"synthetic_grid\"",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.environment.gravity_mps2.z", "-9.81",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.timestep_s", "0.05",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.actors[ego].model", "\"sedan_default\"",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.actors[ego].pose.position_m.y", "-1.75",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result,
               "scenario.routes[ego_lane].waypoints[2].position_m.x", "80",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.sensor_sets[ego_rig].sensors[front_camera].horizontal_fov_deg",
               "90", simconfig::ConfigLayer::kBase, "base.textproto");

  ExpectOrigin(result, "schema_version", "\"1\"",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.id", "\"urban_cut_in\"",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.duration_s", "18",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.environment.weather", "rain",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.environment.friction_coefficient", "0.6",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.actors[ego].initial_speed_mps", "10",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.actors[cut_in].model", "\"suv\"",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.routes[cut_in_path].waypoints[1].heading_deg",
               "-8", simconfig::ConfigLayer::kScenario,
               "urban_cut_in.textproto");
}

TEST(ResolveLayers, LocalOverridesScenarioOverridesBase) {
  const simconfig::LayeredResult result = simconfig::ResolveLayers(
      kSamples / "base.textproto", kSamples / "urban_cut_in.textproto",
      kSamples / "local.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  ASSERT_EQ(result.applied.size(), 3u);
  EXPECT_EQ(result.applied[2].layer, simconfig::ConfigLayer::kLocal);

  ExpectOrigin(result, "scenario.environment.map_name", "\"synthetic_grid\"",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.environment.weather", "rain",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  ExpectOrigin(result, "scenario.environment.visibility_m", "80",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ExpectOrigin(result, "scenario.actors[ego].model", "\"sedan_default\"",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.actors[ego].initial_speed_mps", "6",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ExpectOrigin(result, "scenario.environment.friction_coefficient", "0.6",
               simconfig::ConfigLayer::kScenario, "urban_cut_in.textproto");
  EXPECT_DOUBLE_EQ(result.document.scenario().actors(0).initial_speed_mps(),
                   6.0);
  EXPECT_DOUBLE_EQ(result.document.scenario().environment().visibility_m(),
                   80.0);
  EXPECT_EQ(result.document.scenario().environment().weather(),
            simconfig::v1::WEATHER_RAIN);

  const std::string report = simconfig::FormatInspection(result);
  EXPECT_NE(report.find("Layers\n"), std::string::npos);
  EXPECT_NE(report.find("scenario.actors[ego].initial_speed_mps = 6 (local:"),
            std::string::npos);
  EXPECT_NE(report.find("local.textproto)"), std::string::npos);
  EXPECT_NE(report.find(
                "scenario.environment.weather = rain (scenario:"),
            std::string::npos);
  EXPECT_NE(report.find(
                "scenario.environment.map_name = \"synthetic_grid\" (base:"),
            std::string::npos);
}

TEST(ResolveLayers, DoesNotFollowExtendsInsideLayerFiles) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "stack"
  name: "Stack"
  duration_s: 5
  timestep_s: 0.1
  environment { map_name: "from_base" weather: WEATHER_CLEAR }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "other.textproto", R"(
schema_version: "1"
scenario {
  id: "other"
  name: "Other"
  duration_s: 9
  timestep_s: 0.2
  environment { map_name: "from_other" weather: WEATHER_SNOW }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
extends: "other.textproto"
scenario { name: "Scenario" }
)"));

  const simconfig::LayeredResult layered = simconfig::ResolveLayers(
      dir.path() / "base.textproto", dir.path() / "scenario.textproto");
  ASSERT_TRUE(layered.ok()) << layered.message();
  ExpectOrigin(layered, "scenario.environment.map_name", "\"from_base\"",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(layered, "scenario.name", "\"Scenario\"",
               simconfig::ConfigLayer::kScenario, "scenario.textproto");
  EXPECT_EQ(layered.document.scenario().duration_s(), 5.0);

  const simconfig::LayeredResult followed =
      simconfig::ResolveScenario(dir.path() / "scenario.textproto");
  ASSERT_TRUE(followed.ok()) << followed.message();
  ExpectOrigin(followed, "scenario.environment.map_name", "\"from_other\"",
               simconfig::ConfigLayer::kBase, "other.textproto");
}

TEST(ResolveLayers, TracksWaypointReplacementVectorPartsAndClears) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 10
  timestep_s: 0.1
  environment {
    map_name: "grid"
    weather: WEATHER_CLEAR
    gravity_mps2 { x: 0 y: 0 z: -9.81 }
  }
  actors {
    id: "ego"
    type: ACTOR_TYPE_VEHICLE
    model: "sedan"
    initial_speed_mps: 1
    route_id: "lane"
  }
  routes {
    id: "lane"
    loop: false
    waypoints { position_m { x: 0 y: 0 z: 0 } }
    waypoints { position_m { x: 1 y: 0 z: 0 } }
  }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
scenario {
  name: "Scenario"
  duration_s: 12
  environment { weather: WEATHER_RAIN }
  actors { id: "ego" initial_speed_mps: 2 }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "local.textproto", R"(
scenario {
  description: "desk"
  environment { gravity_mps2 { z: -1.62 } }
  actors { id: "ego" initial_speed_mps: 3 route_id: "" }
  routes {
    id: "lane"
    waypoints { position_m { x: 5 y: 0 z: 0 } }
    waypoints { position_m { x: 6 y: 0 z: 0 } }
  }
}
)"));

  const simconfig::LayeredResult result = simconfig::ResolveLayers(
      dir.path() / "base.textproto", dir.path() / "scenario.textproto",
      dir.path() / "local.textproto");
  ASSERT_TRUE(result.ok()) << result.message();

  ExpectOrigin(result, "scenario.actors[ego].initial_speed_mps", "3",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ExpectOrigin(result, "scenario.actors[ego].model", "\"sedan\"",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.actors[ego].type", "vehicle",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.environment.weather", "rain",
               simconfig::ConfigLayer::kScenario, "scenario.textproto");
  ExpectOrigin(result, "scenario.environment.gravity_mps2.x", "0",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.environment.gravity_mps2.y", "0",
               simconfig::ConfigLayer::kBase, "base.textproto");
  ExpectOrigin(result, "scenario.environment.gravity_mps2.z", "-1.62",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ExpectOrigin(result, "scenario.description", "\"desk\"",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ExpectOrigin(result, "scenario.duration_s", "12",
               simconfig::ConfigLayer::kScenario, "scenario.textproto");
  ExpectOrigin(result, "scenario.routes[lane].waypoints[0].position_m.x", "5",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ExpectOrigin(result, "scenario.routes[lane].loop", "false",
               simconfig::ConfigLayer::kBase, "base.textproto");
  EXPECT_EQ(Find(result, "scenario.actors[ego].route_id"), nullptr);
  EXPECT_FALSE(result.document.scenario().actors(0).has_route_id());
  EXPECT_EQ(Find(result, "scenario.routes[lane].waypoints[0].position_m.x")
                ->layer,
            simconfig::ConfigLayer::kLocal);
}

TEST(ResolveLayers, JsonLocalLayerWins) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 4
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE initial_speed_mps: 1 }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
scenario { actors { id: "ego" initial_speed_mps: 2 } }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "local.json", R"({
  "scenario": {
    "actors": [{ "id": "ego", "initialSpeedMps": 3 }]
  }
})"));

  const simconfig::LayeredResult result = simconfig::ResolveLayers(
      dir.path() / "base.textproto", dir.path() / "scenario.textproto",
      dir.path() / "local.json");
  ASSERT_TRUE(result.ok()) << result.message();
  ExpectOrigin(result, "scenario.actors[ego].initial_speed_mps", "3",
               simconfig::ConfigLayer::kLocal, "local.json");
  ExpectOrigin(result, "scenario.actors[ego].type", "vehicle",
               simconfig::ConfigLayer::kBase, "base.textproto");
}

TEST(ResolveScenario, LocalFieldIsAppliedAndSummaryLoadIgnoresIt) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 4
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE initial_speed_mps: 1 }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "local.textproto", R"(
scenario { actors { id: "ego" initial_speed_mps: 9 } }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
schema_version: "1"
extends: "base.textproto"
local: "local.textproto"
scenario {
  id: "s"
  name: "Scenario"
  duration_s: 4
  actors { id: "ego" initial_speed_mps: 2 }
}
)"));

  const simconfig::LoadResult loaded =
      simconfig::LoadFile(dir.path() / "scenario.textproto");
  ASSERT_TRUE(loaded.ok()) << loaded.message();
  EXPECT_DOUBLE_EQ(loaded.document.scenario().actors(0).initial_speed_mps(),
                   2.0);
  EXPECT_FALSE(loaded.document.has_local());

  const simconfig::LayeredResult inspected =
      simconfig::ResolveScenario(dir.path() / "scenario.textproto");
  ASSERT_TRUE(inspected.ok()) << inspected.message();
  ExpectOrigin(inspected, "scenario.actors[ego].initial_speed_mps", "9",
               simconfig::ConfigLayer::kLocal, "local.textproto");
  ASSERT_EQ(inspected.applied.size(), 3u);
  EXPECT_EQ(inspected.applied[0].layer, simconfig::ConfigLayer::kBase);
  EXPECT_EQ(inspected.applied[1].layer, simconfig::ConfigLayer::kScenario);
  EXPECT_EQ(inspected.applied[2].layer, simconfig::ConfigLayer::kLocal);
}

TEST(ResolveLayers, RejectsBrokenLocalReference) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "base.textproto", R"(
schema_version: "1"
scenario {
  id: "s"
  name: "Base"
  duration_s: 4
  timestep_s: 0.1
  environment { map_name: "grid" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "scenario.textproto", R"(
scenario { name: "Scenario" }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "local.textproto", R"(
scenario { actors { id: "ego" route_id: "missing" } }
)"));

  const simconfig::LayeredResult result = simconfig::ResolveLayers(
      dir.path() / "base.textproto", dir.path() / "scenario.textproto",
      dir.path() / "local.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("unknown route \"missing\""),
            std::string::npos);
}

TEST(ResolveLayers, MissingFileFails) {
  const simconfig::LayeredResult result = simconfig::ResolveLayers(
      kSamples / "missing.textproto", kSamples / "urban_cut_in.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("not a file"), std::string::npos);
}

TEST(ResolveScenario, RejectsExtendsCycle) {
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
  const simconfig::LayeredResult result =
      simconfig::ResolveScenario(dir.path() / "a.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("extends cycle"), std::string::npos);
}
