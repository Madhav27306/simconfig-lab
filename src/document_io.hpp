#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

struct ParsedFile {
  v1::ScenarioDocument document;
  std::filesystem::path path;
  std::vector<std::string> errors;

  bool ok() const { return errors.empty(); }
};

// Read one config file. Does not follow `extends` or `local`.
ParsedFile ReadDocument(const std::filesystem::path& path);

// Stable identity for cycle detection. Prefers a canonical absolute path.
std::string DocumentKey(const std::filesystem::path& path);

}  // namespace internal
}  // namespace simconfig
