#include "simconfig/loader.hpp"
#include "simconfig/summary.hpp"

#include <filesystem>
#include <string>

#include <gtest/gtest.h>

#ifndef SIMCONFIG_SAMPLES_DIR
#error "SIMCONFIG_SAMPLES_DIR is not set"
#endif

namespace {

const std::filesystem::path kSamples{SIMCONFIG_SAMPLES_DIR};

}  // namespace

TEST(FormatSummary, ResolvedScenarioMentionsMergedFields) {
  const simconfig::LoadResult result =
      simconfig::LoadFile(kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(result.ok()) << result.message();

  const std::string summary =
      simconfig::FormatSummary(result.document, result.sources);
  EXPECT_NE(summary.find("Resolved configuration"), std::string::npos);
  EXPECT_NE(summary.find("base.textproto"), std::string::npos);
  EXPECT_NE(summary.find("urban_cut_in.textproto"), std::string::npos);
  EXPECT_NE(summary.find("Scenario urban_cut_in"), std::string::npos);
  EXPECT_NE(summary.find("Name: Urban cut-in"), std::string::npos);
  EXPECT_NE(summary.find("Duration: 18 s"), std::string::npos);
  EXPECT_NE(summary.find("Timestep: 0.05 s"), std::string::npos);
  EXPECT_NE(summary.find("Map: synthetic_grid"), std::string::npos);
  EXPECT_NE(summary.find("Weather: rain"), std::string::npos);
  EXPECT_NE(summary.find("Friction coefficient: 0.6"), std::string::npos);
  EXPECT_NE(summary.find("[ego] Ego sedan (vehicle)"), std::string::npos);
  EXPECT_NE(summary.find("Model: sedan_default"), std::string::npos);
  EXPECT_NE(summary.find("Speed: 10 m/s"), std::string::npos);
  EXPECT_NE(summary.find("Route: ego_lane (Ego through lane, 3 waypoints)"),
            std::string::npos);
  EXPECT_NE(summary.find("[cut_in] Cut-in SUV (vehicle)"), std::string::npos);
  EXPECT_NE(summary.find("[55, -1.75, 0]"), std::string::npos);
  EXPECT_NE(summary.find("[ego_rig] Ego sensor rig"), std::string::npos);
  EXPECT_NE(summary.find("Attached to: ego (Ego sedan)"), std::string::npos);
  EXPECT_NE(summary.find("[roof_lidar] Roof lidar (lidar)"), std::string::npos);
  EXPECT_NE(summary.find("Channels: 32"), std::string::npos);
  EXPECT_NE(summary.find("Gravity: [0, 0, -9.81] m/s^2"), std::string::npos);
}

TEST(FormatSummary, EmptyDocumentIsReadable) {
  const simconfig::v1::ScenarioDocument document;
  const std::string summary = simconfig::FormatSummary(document);
  EXPECT_NE(summary.find("Scenario\n"), std::string::npos);
  EXPECT_NE(summary.find("Name: (unset)"), std::string::npos);
  EXPECT_NE(summary.find("Actors (0)"), std::string::npos);
  EXPECT_NE(summary.find("Routes (0)"), std::string::npos);
  EXPECT_NE(summary.find("Sensor sets (0)"), std::string::npos);
}
