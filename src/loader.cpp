#include "simconfig/loader.hpp"

#include "merge.hpp"
#include "parse.hpp"
#include "validate.hpp"

#include <algorithm>
#include <fstream>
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

std::string IdentityKey(const std::filesystem::path& path) {
  std::error_code error;
  if (std::filesystem::exists(path, error)) {
    const std::filesystem::path canonical =
        std::filesystem::weakly_canonical(path, error);
    if (!error) {
      return canonical.generic_string();
    }
  }
  return std::filesystem::absolute(path).lexically_normal().generic_string();
}

std::string ReadFile(const std::filesystem::path& path, std::string* error) {
  std::ifstream input(path, std::ios::in | std::ios::binary);
  if (!input) {
    *error = "cannot read " + DisplayPath(path);
    return {};
  }
  std::ostringstream buffer;
  buffer << input.rdbuf();
  if (!input && !input.eof()) {
    *error = "cannot read " + DisplayPath(path);
    return {};
  }
  return buffer.str();
}

void PrefixErrors(const std::string& filename, std::vector<std::string>* errors) {
  for (std::string& error : *errors) {
    error = filename + ": " + error;
  }
}

LoadResult LoadImpl(const std::filesystem::path& path,
                    std::vector<std::string>* stack, bool is_root) {
  LoadResult result;
  const std::string display = DisplayPath(path);
  std::error_code fs_error;
  if (!std::filesystem::is_regular_file(path, fs_error)) {
    result.errors.push_back("cannot read " + display + ": not a file");
    return result;
  }

  const std::string key = IdentityKey(path);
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

  internal::ConfigFormat format = internal::ConfigFormat::kTextProto;
  std::string format_error;
  if (!internal::DetectFormat(path, &format, &format_error)) {
    result.errors.push_back(display + ": " + format_error);
    return result;
  }

  std::string read_error;
  const std::string content = ReadFile(path, &read_error);
  if (!read_error.empty()) {
    result.errors.push_back(read_error);
    return result;
  }

  v1::ScenarioDocument parsed;
  std::vector<std::string> parse_errors =
      internal::ParseDocument(content, format, &parsed);
  if (!parse_errors.empty()) {
    PrefixErrors(display, &parse_errors);
    result.errors = std::move(parse_errors);
    return result;
  }

  internal::CheckLocalIds(display, parsed, &result.errors);
  if (!result.ok()) {
    return result;
  }

  if (parsed.has_extends()) {
    const std::filesystem::path extends_path(std::string(parsed.extends()));
    if (extends_path.empty()) {
      result.errors.push_back(display + ": extends is empty");
      return result;
    }
    if (extends_path.is_absolute()) {
      result.errors.push_back(display + ": extends must be a relative path");
      return result;
    }
    const std::filesystem::path base_path =
        path.parent_path() / extends_path;
    LoadResult base = LoadImpl(base_path, stack, false);
    if (!base.ok()) {
      return base;
    }
    result.document = internal::MergeDocuments(base.document, parsed);
    result.sources = std::move(base.sources);
  } else {
    result.document = std::move(parsed);
  }
  result.document.clear_extends();
  result.sources.push_back(path.lexically_normal());

  if (is_root) {
    internal::ValidateResolved(result.document, &result.errors);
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
  return LoadImpl(path, &stack, true);
}

}  // namespace simconfig
