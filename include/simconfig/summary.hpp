#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {

// Human-readable view of a scenario document. When `sources` is non-empty,
// the summary lists those files in resolution order (base first).
std::string FormatSummary(
    const v1::ScenarioDocument& document,
    const std::vector<std::filesystem::path>& sources = {});

}  // namespace simconfig
