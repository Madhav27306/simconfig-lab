#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {

enum class FieldChange {
  kRemoved,
  kChanged,
  kAdded,
};

struct FieldDiff {
  FieldChange change;
  std::string path;
  std::string old_value;
  std::string new_value;
};

struct DiffResult {
  // Removed, then changed, then added. Each group is sorted by field path.
  std::vector<FieldDiff> changes;
  std::vector<std::string> errors;

  bool ok() const { return errors.empty(); }
  std::string message() const;
};

// Compare resolved leaf values. `extends` is not itself a leaf.
DiffResult DiffDocuments(const v1::ScenarioDocument& before,
                         const v1::ScenarioDocument& after);

// Load both files the same way `summary` does (follow `extends`, ignore
// `local`) and compare the resolved documents.
DiffResult DiffFiles(const std::filesystem::path& before,
                     const std::filesystem::path& after);

std::string FormatDiff(const DiffResult& result);

}  // namespace simconfig
