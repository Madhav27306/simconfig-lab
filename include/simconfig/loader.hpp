#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {

// Result of loading one config file and resolving its `extends` chain.
struct LoadResult {
  v1::ScenarioDocument document;
  // Base file first, then each overlay up to the file that was requested.
  std::vector<std::filesystem::path> sources;
  std::vector<std::string> errors;

  bool ok() const { return errors.empty(); }
  std::string message() const;
};

// Load `path` (.textproto, .pbtxt, .prototxt, or .json), merge any relative
// `extends` documents, and validate the resolved scenario.
LoadResult LoadFile(const std::filesystem::path& path);

}  // namespace simconfig
