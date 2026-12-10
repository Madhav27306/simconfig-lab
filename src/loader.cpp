#include "simconfig/loader.hpp"

#include "document_io.hpp"
#include "merge.hpp"
#include "validate.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

namespace simconfig {
namespace {

struct StackGuard {
  std::vector<std::string>& stack;
  explicit StackGuard(std::vector<std::string>& in_progress, std::string key)
      : stack(in_progress) {
    stack.push_back(std::move(key));
  }
  ~StackGuard() { stack.pop_back(); }
  StackGuard(const StackGuard&) = delete;
  StackGuard& operator=(const StackGuard&) = delete;
};

std::string DisplayPath(const std::filesystem::path& path) {
  return path.lexically_normal().generic_string();
}

LoadResult LoadImpl(const std::filesystem::path& path,
                    std::vector<std::string>* stack,
                    internal::TypeTracker* types, bool is_root) {
  LoadResult result;
  const std::string display = DisplayPath(path);
  std::error_code fs_error;
  if (!std::filesystem::is_regular_file(path, fs_error)) {
    result.errors.push_back("cannot read " + display + ": not a file");
    return result;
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
    result.errors.push_back("extends cycle detected: " + chain.str());
    return result;
  }
  if (stack->size() >= 8) {
    result.errors.push_back("extends chain is deeper than 8 files at " +
                            display);
    return result;
  }

  StackGuard guard(*stack, key);
  internal::ParsedFile file = internal::ReadDocument(path);
  if (!file.ok()) {
    result.errors = std::move(file.errors);
    return result;
  }

  if (file.document.has_extends()) {
    const std::filesystem::path extends_path(std::string(file.document.extends()));
    if (extends_path.empty()) {
      result.errors.push_back(display + ": extends is empty");
      return result;
    }
    if (extends_path.is_absolute()) {
      result.errors.push_back(display + ": extends must be a relative path");
      return result;
    }
    const std::filesystem::path base_path = path.parent_path() / extends_path;
    LoadResult base = LoadImpl(base_path, stack, types, false);
    if (!base.ok()) {
      return base;
    }
    internal::NoteTypeOverrides(types, file.document, display);
    result.document = internal::MergeDocuments(base.document, file.document);
    result.sources = std::move(base.sources);
  } else {
    internal::NoteTypeOverrides(types, file.document, display);
    result.document = std::move(file.document);
  }
  result.document.clear_extends();
  result.document.clear_local();
  result.sources.push_back(path.lexically_normal());

  if (is_root) {
    internal::ValidateResolved(result.document, &result.errors);
    if (types != nullptr) {
      internal::AppendConflictMessages(*types, &result.errors);
    }
  }
  return result;
}

}  // namespace

std::string LoadResult::message() const {
  std::ostringstream out;
  for (std::size_t i = 0; i < errors.size(); ++i) {
    if (i != 0) {
      out << '\n';
    }
    out << errors[i];
  }
  return out.str();
}

LoadResult LoadFile(const std::filesystem::path& path) {
  std::vector<std::string> stack;
  internal::TypeTracker types;
  return LoadImpl(path, &stack, &types, true);
}

}  // namespace simconfig
