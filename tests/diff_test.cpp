#include "simconfig/diff.hpp"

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
    path_ = std::filesystem::temp_directory_path() / "simconfig-diff" /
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

const simconfig::FieldDiff* Find(const simconfig::DiffResult& result,
                                 const std::string& path) {
  for (const simconfig::FieldDiff& diff : result.changes) {
    if (diff.path == path) {
      return &diff;
    }
  }
  return nullptr;
}

}  // namespace

TEST(DiffFiles, ReportsAddedRemovedAndChanged) {
  TempDir dir;
  ASSERT_TRUE(WriteFile(dir.path() / "left.textproto", R"(
schema_version: "1"
scenario {
  id: "a"
  name: "Left"
  description: "old"
  duration_s: 4
  timestep_s: 0.1
  environment { map_name: "grid" weather: WEATHER_CLEAR }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE initial_speed_mps: 1 }
}
)"));
  ASSERT_TRUE(WriteFile(dir.path() / "right.textproto", R"(
schema_version: "1"
scenario {
  id: "a"
  name: "Right"
  duration_s: 4
  timestep_s: 0.2
  environment { map_name: "grid" weather: WEATHER_RAIN }
  actors { id: "ego" type: ACTOR_TYPE_VEHICLE initial_speed_mps: 1 model: "sedan" }
}
)"));

  const simconfig::DiffResult result = simconfig::DiffFiles(
      dir.path() / "left.textproto", dir.path() / "right.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  const std::string text = simconfig::FormatDiff(result);
  const std::string expected =
      "1 removed, 3 changed, 1 added\n"
      "removed scenario.description\n"
      "  old: \"old\"\n"
      "changed scenario.environment.weather\n"
      "  old: clear\n"
      "  new: rain\n"
      "changed scenario.name\n"
      "  old: \"Left\"\n"
      "  new: \"Right\"\n"
      "changed scenario.timestep_s\n"
      "  old: 0.1\n"
      "  new: 0.2\n"
      "added scenario.actors[ego].model\n"
      "  new: \"sedan\"\n";
  EXPECT_EQ(text, expected);
  EXPECT_EQ(Find(result, "scenario.environment.map_name"), nullptr);
  EXPECT_EQ(Find(result, "scenario.actors[ego].initial_speed_mps"), nullptr);

  const simconfig::FieldDiff* model =
      Find(result, "scenario.actors[ego].model");
  ASSERT_NE(model, nullptr);
  EXPECT_EQ(model->change, simconfig::FieldChange::kAdded);
  EXPECT_EQ(model->new_value, "\"sedan\"");
  EXPECT_TRUE(model->old_value.empty());
}

TEST(DiffFiles, IdenticalConfigsHaveNoDifferences) {
  const simconfig::DiffResult result = simconfig::DiffFiles(
      kSamples / "base.textproto", kSamples / "base.textproto");
  ASSERT_TRUE(result.ok()) << result.message();
  EXPECT_TRUE(result.changes.empty());
  EXPECT_EQ(simconfig::FormatDiff(result), "no differences\n");
}

TEST(DiffFiles, SampleScenarioOverridesBase) {
  const simconfig::DiffResult result = simconfig::DiffFiles(
      kSamples / "base.textproto", kSamples / "urban_cut_in.textproto");
  ASSERT_TRUE(result.ok()) << result.message();

  const simconfig::FieldDiff* speed =
      Find(result, "scenario.actors[ego].initial_speed_mps");
  ASSERT_NE(speed, nullptr);
  EXPECT_EQ(speed->change, simconfig::FieldChange::kChanged);
  EXPECT_EQ(speed->old_value, "8");
  EXPECT_EQ(speed->new_value, "10");

  const simconfig::FieldDiff* weather =
      Find(result, "scenario.environment.weather");
  ASSERT_NE(weather, nullptr);
  EXPECT_EQ(weather->old_value, "clear");
  EXPECT_EQ(weather->new_value, "rain");

  const simconfig::FieldDiff* cut_in =
      Find(result, "scenario.actors[cut_in].id");
  ASSERT_NE(cut_in, nullptr);
  EXPECT_EQ(cut_in->change, simconfig::FieldChange::kAdded);
  EXPECT_EQ(cut_in->new_value, "\"cut_in\"");

  EXPECT_EQ(Find(result, "scenario.environment.map_name"), nullptr);
  EXPECT_EQ(Find(result, "scenario.timestep_s"), nullptr);

  const std::string text = simconfig::FormatDiff(result);
  EXPECT_NE(text.find("changed scenario.actors[ego].initial_speed_mps\n"),
            std::string::npos);
  EXPECT_NE(text.find("  old: 8\n"), std::string::npos);
  EXPECT_NE(text.find("  new: 10\n"), std::string::npos);
}

TEST(DiffFiles, MissingFileFails) {
  const simconfig::DiffResult result = simconfig::DiffFiles(
      kSamples / "missing.textproto", kSamples / "base.textproto");
  EXPECT_FALSE(result.ok());
  EXPECT_NE(result.message().find("not a file"), std::string::npos);
  EXPECT_TRUE(result.changes.empty());
}
