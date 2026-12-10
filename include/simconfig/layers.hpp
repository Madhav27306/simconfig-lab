#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {

// Precedence is low to high: base, then scenario, then local.
enum class ConfigLayer {
  kBase,
  kScenario,
  kLocal,
};

inline const char* ToString(ConfigLayer layer) {
  switch (layer) {
    case ConfigLayer::kBase:
      return "base";
    case ConfigLayer::kScenario:
      return "scenario";
    case ConfigLayer::kLocal:
      return "local";
  }
  return "unknown";
}

struct AppliedLayer {
  ConfigLayer layer;
  std::filesystem::path path;
};

// One effective leaf and the layer that supplied the winning value.
struct FieldProvenance {
  std::string path;
  std::string value;
  ConfigLayer layer;
  std::filesystem::path source;
};

struct LayeredResult {
  v1::ScenarioDocument document;
  // Applied files, lowest precedence first.
  std::vector<AppliedLayer> applied;
  std::vector<FieldProvenance> fields;
  std::vector<std::string> errors;

  bool ok() const { return errors.empty(); }
  std::string message() const;
};

// Merge three explicit layer files. `local` may be empty.
// `extends` and `local` inside each file are not followed.
LayeredResult ResolveLayers(const std::filesystem::path& base,
                            const std::filesystem::path& scenario,
                            const std::filesystem::path& local = {});

// Treat `scenario` as the scenario layer. Its `extends` chain is the base
// layer (each file keeps its own source). A `local` flag wins over a `local`
// path written in the scenario file.
LayeredResult ResolveScenario(const std::filesystem::path& scenario,
                              const std::filesystem::path& local = {});

// Resolved leaves with layer and source, for `simcfg inspect`.
std::string FormatInspection(const LayeredResult& result);

}  // namespace simconfig
