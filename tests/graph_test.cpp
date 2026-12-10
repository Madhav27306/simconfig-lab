#include "simconfig/graph.hpp"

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
    path_ = std::filesystem::temp_directory_path() / "simconfig-graph" /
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

std::string EdgeLine(const std::string& dot, const std::string& label) {
  const std::string needle = "[label=\"" + label + "\"]";
  const std::size_t label_at = dot.find(needle);
  if (label_at == std::string::npos) {
    return {};
  }
  const std::size_t line_start = dot.rfind('\n', label_at);
  const std::size_t start =
      line_start == std::string::npos ? 0 : line_start + 1;
  const std::size_t line_end = dot.find('\n', label_at);
  return dot.substr(start, line_end - start);
}

}  // namespace

TEST(GraphFile, SampleLinksExtendsRouteAndSensorSet) {
  const simconfig::GraphResult result =
      simconfig::GraphFile(kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  EXPECT_EQ(result.dot.rfind("digraph simconfig {\n", 0), 0u);
  EXPECT_NE(result.dot.find("rankdir=LR;"), std::string::npos);
  EXPECT_EQ(result.dot.substr(result.dot.size() - 2), "}\n");

  const std::string extends = EdgeLine(result.dot, "extends");
  ASSERT_FALSE(extends.empty()) << result.dot;
  const auto scenario_at = extends.find("urban_cut_in.textproto");
  const auto base_at = extends.find("base.textproto");
  ASSERT_NE(scenario_at, std::string::npos);
  ASSERT_NE(base_at, std::string::npos);
  EXPECT_LT(scenario_at, base_at);

  EXPECT_NE(result.dot.find("\"actor:ego\" -> \"route:ego_lane\" [label=\"route\"];"),
            std::string::npos);
  EXPECT_NE(
      result.dot.find(
          "\"actor:cut_in\" -> \"route:cut_in_path\" [label=\"route\"];"),
      std::string::npos);
  EXPECT_NE(result.dot.find(
                "\"sensor_set:ego_rig\" -> \"actor:ego\" [label=\"attached\"];"),
            std::string::npos);
  EXPECT_EQ(result.dot.find("[label=\"local\"]"), std::string::npos);
  EXPECT_NE(result.dot.find("[label=\"base.textproto\", shape=note];"),
            std::string::npos);
}

TEST(GraphFile, ExtendsChainAndLocalEdge) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "a.textproto", R"(
schema_version: "1"
scenario {
  id: "a"
  name: "A"
  duration_s: 2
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
  ASSERT_TRUE(WriteFile(dir.path() / "b.textproto", R"(
extends: "a.textproto"
scenario { name: "B" }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "c.textproto", R"(
extends: "b.textproto"
local: "desk.textproto"
scenario { name: "C" }
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "desk.textproto", R"(
scenario { actors { id: "ego" initial_speed_mps: 4 } }
)"));

  const simconfig::GraphResult result =
      simconfig::GraphFile(dir.path() / "c.textproto");
  ASSERT_TRUE(result.ok()) << result.message();

  const std::string b_to_a = EdgeLine(result.dot, "extends");
  ASSERT_FALSE(b_to_a.empty()) << result.dot;
  EXPECT_LT(b_to_a.find("b.textproto"), b_to_a.find("a.textproto"));
  EXPECT_NE(result.dot.find("c.textproto\" -> "), std::string::npos);

  int extends_edges = 0;
  for (std::size_t at = 0; (at = result.dot.find("[label=\"extends\"]", at)) !=
                           std::string::npos;
       at += 1) {
    ++extends_edges;
  }
  EXPECT_EQ(extends_edges, 2);

  const std::string local = EdgeLine(result.dot, "local");
  ASSERT_FALSE(local.empty()) << result.dot;
  EXPECT_LT(local.find("c.textproto"), local.find("desk.textproto"));
  EXPECT_NE(result.dot.find("\"actor:ego\" -> \"route:lane\" [label=\"route\"];"),
            std::string::npos);
  EXPECT_NE(
      result.dot.find("\"sensor_set:rig\" -> \"actor:ego\" [label=\"attached\"];"),
      std::string::npos);
}

TEST(GraphFile, EscapesQuotesInNodeIds) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "quoted.textproto", R"(
schema_version: "1"
scenario {
  id: "q"
  name: "Q"
  duration_s: 1
  timestep_s: 0.1
  environment { map_name: "m" }
  actors { id: "a\"b" type: ACTOR_TYPE_VEHICLE }
}
)"));
  const simconfig::GraphResult result =
      simconfig::GraphFile(dir.path() / "quoted.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  EXPECT_NE(result.dot.find("\"actor:a\\\"b\""), std::string::npos);
  EXPECT_NE(result.dot.find("label=\"actor a\\\"b\""), std::string::npos);
}

TEST(GraphFile, InvalidConfigFails) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "bad.textproto", R"(
schema_version: "1"
scenario {
  id: "bad"
  name: "Bad"
  duration_s: 1
  timestep_s: 0.1
  environment { map_name: "m" }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE route_id: "missing" }
}
)"));
  const simconfig::GraphResult result =
      simconfig::GraphFile(dir.path() / "bad.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_TRUE(result.dot.empty());
  EXPECT_NE(result.message().find("unknown route \"missing\""),
            std::string::npos);
}
