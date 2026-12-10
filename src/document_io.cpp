#include "document_io.hpp"

#include "parse.hpp"
#include "validate.hpp"

#include <fstream>
#include <sstream>

namespace simconfig {
namespace internal {
namespace {

std::string DisplayPath(const std::filesystem::path& path) {
  return path.lexically_normal().generic_string();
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

void PrefixErrors(const std::string& filename,
                  std::vector<std::string>* errors) {
  for (std::string& error : *errors) {
    error = filename + ": " + error;
  }
}

}  // namespace

std::string DocumentKey(const std::filesystem::path& path) {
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

ParsedFile ReadDocument(const std::filesystem::path& path) {
  ParsedFile file;
  file.path = path.lexically_normal();
  const std::string display = file.path.generic_string();
  std::error_code fs_error;
  if (!std::filesystem::is_regular_file(path, fs_error)) {
    file.errors.push_back("cannot read " + display + ": not a file");
    return file;
  }

  ConfigFormat format = ConfigFormat::kTextProto;
  std::string format_error;
  if (!DetectFormat(path, &format, &format_error)) {
    file.errors.push_back(display + ": " + format_error);
    return file;
  }

  std::string read_error;
  const std::string content = ReadFile(path, &read_error);
  if (!read_error.empty()) {
    file.errors.push_back(read_error);
    return file;
  }

  file.errors = ParseDocument(content, format, &file.document);
  if (!file.errors.empty()) {
    PrefixErrors(display, &file.errors);
    return file;
  }
  CheckLocalIds(display, file.document, &file.errors);
  return file;
}

}  // namespace internal
}  // namespace simconfig
