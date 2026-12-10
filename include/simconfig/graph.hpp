#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace simconfig {

struct GraphResult {
  std::string dot;
  std::vector<std::string> errors;

  bool ok() const { return errors.empty(); }
  std::string message() const;
};

// Dependency graph for one config. File edges are `extends` and `local`.
// Scenario edges are actor route references and sensor-set attachments.
// `local` overrides a `local` path written in the file.
GraphResult GraphFile(const std::filesystem::path& config,
                      const std::filesystem::path& local = {});

}  // namespace simconfig
