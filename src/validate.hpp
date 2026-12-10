#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "simconfig/validate.hpp"
#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

struct TypeOrigin {
  std::string type_name;
  std::string source;
};

// Tracks actor and sensor types as layers are applied, low precedence first.
struct TypeTracker {
  std::unordered_map<std::string, TypeOrigin> actors;
  std::unordered_map<std::string, TypeOrigin> sensors;
  std::vector<Diagnostic> conflicts;
};

// Id presence and uniqueness inside one file. Partial overlays are allowed.
void CheckLocalIds(const std::string& filename,
                   const v1::ScenarioDocument& document,
                   std::vector<std::string>* errors);

// Schema, range, reference, and semantic checks. Messages are `code: detail`.
void ValidateResolved(const v1::ScenarioDocument& document,
                      std::vector<std::string>* errors);

// Record a type change when `overlay` sets a different actor or sensor type
// than an earlier layer. `source_path` is the file that contains `overlay`.
void NoteTypeOverrides(TypeTracker* tracker,
                       const v1::ScenarioDocument& overlay,
                       const std::string& source_path);

void AppendConflictMessages(const TypeTracker& tracker,
                            std::vector<std::string>* errors);

}  // namespace internal
}  // namespace simconfig
