#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {

// One deterministic validation finding. `message()` is `code` + ": " + `detail`.
struct Diagnostic {
  std::string code;
  std::string detail;

  std::string message() const { return code + ": " + detail; }
};

struct ValidationResult {
  std::vector<Diagnostic> diagnostics;
  // Load failures and diagnostic messages, in report order.
  std::vector<std::string> errors;

  bool ok() const { return errors.empty(); }
  std::string message() const;
};

// Schema, range, referential, and semantic checks on one resolved document.
// Override conflicts need the layer stack; use ValidateFile or ValidateLayers.
ValidationResult ValidateDocument(const v1::ScenarioDocument& document);

// Load `path` (follow `extends`) and return load plus validation errors.
ValidationResult ValidateFile(const std::filesystem::path& path);

// Resolve base, then scenario, then optional local, and validate the result,
// including type changes across layers.
ValidationResult ValidateLayers(const std::filesystem::path& base,
                                const std::filesystem::path& scenario,
                                const std::filesystem::path& local = {});

}  // namespace simconfig
