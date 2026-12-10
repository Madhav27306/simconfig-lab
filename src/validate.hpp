#pragma once

#include <string>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

// Checks id presence and uniqueness inside a single file. Does not require
// the file to be a complete scenario, so partial overlays can extend a base.
void CheckLocalIds(const std::string& filename,
                   const v1::ScenarioDocument& document,
                   std::vector<std::string>* errors);

// Checks the fully merged document: required fields and cross-references.
void ValidateResolved(const v1::ScenarioDocument& document,
                      std::vector<std::string>* errors);

}  // namespace internal
}  // namespace simconfig
