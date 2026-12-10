#include "simconfig/layers.hpp"

#include "document_io.hpp"
#include "merge.hpp"
#include "provenance.hpp"
#include "validate.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

namespace simconfig {
namespace {

struct ChainPop {
  std::vector<std::string>& stack;
  bool active = false;
  explicit ChainPop(std::vector<std::string>& in_progress) : stack(in_progress) {}
  void Push(std::string key) {
    stack.push_back(std::move(key));
    active = true;
  }
  ~ChainPop() {
    if (active && !stack.empty()) {
      stack.pop_back();
    }
  }
  ChainPop(const ChainPop&) = delete;
  ChainPop& operator=(const ChainPop&) = delete;
};

std::string DisplayPath(const std::filesystem::path& path) {
  return path.lexically_normal().generic_string();
}

void MergeOverlay(LayeredResult* result, const v1::ScenarioDocument& overlay) {
  if (result->applied.empty()) {
    result->document = overlay;
    return;
  }
  result->document = internal::MergeDocuments(result->document, overlay);
}

void ApplyOverlay(LayeredResult* result, internal::ProvenanceMap* provenance,
                  internal::TypeTracker* types, v1::ScenarioDocument overlay,
                  ConfigLayer layer, const std::filesystem::path& source) {
  overlay.clear_extends();
  overlay.clear_local();
  internal::NoteTypeOverrides(types, overlay, source.generic_string());
  internal::ApplyProvenance(provenance, overlay, layer, source);
  MergeOverlay(result, overlay);
  result->applied.push_back(AppliedLayer{layer, source});
}

bool ApplyChain(LayeredResult* result, internal::ProvenanceMap* provenance,
                internal::TypeTracker* types, const std::filesystem::path& path,
                std::vector<std::string>* stack, bool is_scenario,
                const std::filesystem::path& local_flag) {
  std::error_code fs_error;
  if (!std::filesystem::is_regular_file(path, fs_error)) {
    result->errors.push_back("cannot read " + DisplayPath(path) +
                             ": not a file");
    return false;
  }
  const std::string key = internal::DocumentKey(path);
  if (std::find(stack->begin(), stack->end(), key) != stack->end()) {
    std::ostringstream chain;
    for (std::size_t i = 0; i < stack->size(); ++i) {
      if (i != 0) {
        chain << " -> ";
      }
      chain << (*stack)[i];
    }
    chain << " -> " << key;
    result->errors.push_back("extends cycle detected: " + chain.str());
    return false;
  }
  if (stack->size() >= 8) {
    result->errors.push_back("extends chain is deeper than 8 files at " +
                             DisplayPath(path));
    return false;
  }

  ChainPop guard(*stack);
  guard.Push(key);

  internal::ParsedFile file = internal::ReadDocument(path);
  if (!file.ok()) {
    result->errors = std::move(file.errors);
    return false;
  }

  std::filesystem::path extends_path;
  if (file.document.has_extends()) {
    extends_path = std::filesystem::path(std::string(file.document.extends()));
    if (extends_path.empty()) {
      result->errors.push_back(file.path.generic_string() + ": extends is empty");
      return false;
    }
    if (extends_path.is_absolute()) {
      result->errors.push_back(file.path.generic_string() +
                               ": extends must be a relative path");
      return false;
    }
  }
  const std::string local_field = file.document.has_local()
                                      ? std::string(file.document.local())
                                      : std::string();
  if (file.document.has_extends()) {
    const std::filesystem::path base_path = path.parent_path() / extends_path;
    if (!ApplyChain(result, provenance, types, base_path, stack, false, {})) {
      return false;
    }
  }

  const ConfigLayer layer =
      is_scenario ? ConfigLayer::kScenario : ConfigLayer::kBase;
  ApplyOverlay(result, provenance, types, std::move(file.document), layer,
               file.path);

  if (!is_scenario) {
    return true;
  }

  std::filesystem::path local_path = local_flag;
  if (local_path.empty() && !local_field.empty()) {
    const std::filesystem::path relative(local_field);
    if (relative.is_absolute()) {
      result->errors.push_back(file.path.generic_string() +
                               ": local must be a relative path");
      return false;
    }
    local_path = path.parent_path() / relative;
  }
  if (local_path.empty()) {
    return true;
  }

  internal::ParsedFile local_file = internal::ReadDocument(local_path);
  if (!local_file.ok()) {
    result->errors = std::move(local_file.errors);
    return false;
  }
  ApplyOverlay(result, provenance, types, std::move(local_file.document),
               ConfigLayer::kLocal, local_file.path);
  return true;
}

void FillFields(LayeredResult* result, const internal::ProvenanceMap& provenance) {
  result->document.clear_extends();
  result->document.clear_local();
  for (const internal::Leaf& leaf : internal::CollectLeaves(result->document)) {
    const auto found = provenance.find(leaf.path);
    if (found == provenance.end()) {
      result->errors.push_back("internal: missing provenance for " + leaf.path);
      continue;
    }
    if (found->second.value != leaf.value) {
      result->errors.push_back("internal: provenance value mismatch for " +
                               leaf.path);
      continue;
    }
    result->fields.push_back(FieldProvenance{leaf.path, leaf.value,
                                              found->second.layer,
                                              found->second.source});
  }
}

void Finish(LayeredResult* result, const internal::ProvenanceMap& provenance,
            const internal::TypeTracker& types) {
  FillFields(result, provenance);
  internal::ValidateResolved(result->document, &result->errors);
  internal::AppendConflictMessages(types, &result->errors);
}

}  // namespace

std::string LayeredResult::message() const {
  std::ostringstream out;
  for (std::size_t i = 0; i < errors.size(); ++i) {
    if (i != 0) {
      out << '\n';
    }
    out << errors[i];
  }
  return out.str();
}

LayeredResult ResolveLayers(const std::filesystem::path& base,
                            const std::filesystem::path& scenario,
                            const std::filesystem::path& local) {
  LayeredResult result;
  if (base.empty()) {
    result.errors.push_back("base layer path is required");
    return result;
  }
  if (scenario.empty()) {
    result.errors.push_back("scenario layer path is required");
    return result;
  }

  struct Item {
    ConfigLayer layer;
    std::filesystem::path path;
  };
  std::vector<Item> items = {{ConfigLayer::kBase, base},
                             {ConfigLayer::kScenario, scenario}};
  if (!local.empty()) {
    items.push_back(Item{ConfigLayer::kLocal, local});
  }

  internal::ProvenanceMap provenance;
  internal::TypeTracker types;
  for (const Item& item : items) {
    internal::ParsedFile file = internal::ReadDocument(item.path);
    if (!file.ok()) {
      result.errors = std::move(file.errors);
      return result;
    }
    ApplyOverlay(&result, &provenance, &types, std::move(file.document),
                 item.layer, file.path);
  }
  Finish(&result, provenance, types);
  return result;
}

LayeredResult ResolveScenario(const std::filesystem::path& scenario,
                              const std::filesystem::path& local) {
  LayeredResult result;
  if (scenario.empty()) {
    result.errors.push_back("scenario path is required");
    return result;
  }
  internal::ProvenanceMap provenance;
  internal::TypeTracker types;
  std::vector<std::string> stack;
  if (!ApplyChain(&result, &provenance, &types, scenario, &stack, true, local)) {
    return result;
  }
  Finish(&result, provenance, types);
  return result;
}

std::string FormatInspection(const LayeredResult& result) {
  std::ostringstream out;
  out << "Layers\n";
  if (result.applied.empty()) {
    out << "  (none)\n";
  }
  for (const AppliedLayer& layer : result.applied) {
    out << "  " << ToString(layer.layer) << ": " << layer.path.generic_string()
        << '\n';
  }
  out << '\n';
  for (const FieldProvenance& field : result.fields) {
    out << field.path << " = " << field.value << " (" << ToString(field.layer)
        << ": " << field.source.generic_string() << ")\n";
  }
  return out.str();
}

}  // namespace simconfig
