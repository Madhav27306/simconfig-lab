#include "parse.hpp"

#include <sstream>
#include <string>

#include <google/protobuf/io/tokenizer.h>
#include <google/protobuf/json/json.h>
#include <google/protobuf/text_format.h>

namespace simconfig {
namespace internal {
namespace {

class TextErrorCollector : public google::protobuf::io::ErrorCollector {
 public:
  void RecordError(int line, google::protobuf::io::ColumnNumber column,
                   absl::string_view message) override {
    errors_.push_back(std::to_string(line + 1) + ":" +
                      std::to_string(column + 1) + ": " +
                      std::string(message));
  }

  const std::vector<std::string>& errors() const { return errors_; }

 private:
  std::vector<std::string> errors_;
};

std::string ExtensionOf(const std::filesystem::path& path) {
  std::string ext = path.extension().string();
  for (char& ch : ext) {
    if (ch >= 'A' && ch <= 'Z') {
      ch = static_cast<char>(ch - 'A' + 'a');
    }
  }
  return ext;
}

}  // namespace

bool DetectFormat(const std::filesystem::path& path, ConfigFormat* format,
                  std::string* error) {
  const std::string ext = ExtensionOf(path);
  if (ext == ".textproto" || ext == ".pbtxt" || ext == ".prototxt") {
    *format = ConfigFormat::kTextProto;
    return true;
  }
  if (ext == ".json") {
    *format = ConfigFormat::kJson;
    return true;
  }
  *error = "unsupported config extension \"" + ext +
           "\" (expected .textproto, .pbtxt, .prototxt, or .json)";
  return false;
}

std::vector<std::string> ParseDocument(std::string_view content,
                                       ConfigFormat format,
                                       v1::ScenarioDocument* document) {
  document->Clear();
  if (format == ConfigFormat::kTextProto) {
    TextErrorCollector collector;
    google::protobuf::TextFormat::Parser parser;
    parser.RecordErrorsTo(&collector);
    if (!parser.ParseFromString(content, document)) {
      if (collector.errors().empty()) {
        return {"invalid textproto"};
      }
      return collector.errors();
    }
    return {};
  }

  google::protobuf::json::ParseOptions options;
  options.ignore_unknown_fields = false;
  const absl::Status status = google::protobuf::json::JsonStringToMessage(
      content, document, options);
  if (!status.ok()) {
    return {std::string(status.message())};
  }
  return {};
}

}  // namespace internal
}  // namespace simconfig
