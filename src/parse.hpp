#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

enum class ConfigFormat {
  kTextProto,
  kJson,
};

// Selects a parser from the file extension. On failure, returns false and
// appends one error.
bool DetectFormat(const std::filesystem::path& path, ConfigFormat* format,
                  std::string* error);

// Parses `content` into `document`. Returns parse errors; an empty vector
// means success. `document` is cleared first.
std::vector<std::string> ParseDocument(std::string_view content,
                                       ConfigFormat format,
                                       v1::ScenarioDocument* document);

}  // namespace internal
}  // namespace simconfig
