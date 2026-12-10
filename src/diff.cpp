#include "simconfig/diff.hpp"

#include "provenance.hpp"
#include "simconfig/loader.hpp"

#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace simconfig {
namespace {

const char* ChangeName(FieldChange change) {
  switch (change) {
    case FieldChange::kRemoved:
      return "removed";
    case FieldChange::kChanged:
      return "changed";
    case FieldChange::kAdded:
      return "added";
  }
  return "unknown";
}

std::map<std::string, std::string> LeafMap(const v1::ScenarioDocument& document) {
  std::map<std::string, std::string> fields;
  for (const internal::Leaf& leaf : internal::CollectLeaves(document)) {
    fields.insert_or_assign(leaf.path, leaf.value);
  }
  return fields;
}

}  // namespace

std::string DiffResult::message() const {
  std::ostringstream out;
  for (std::size_t i = 0; i < errors.size(); ++i) {
    if (i != 0) {
      out << '\n';
    }
    out << errors[i];
  }
  return out.str();
}

DiffResult DiffDocuments(const v1::ScenarioDocument& before,
                         const v1::ScenarioDocument& after) {
  const std::map<std::string, std::string> left = LeafMap(before);
  const std::map<std::string, std::string> right = LeafMap(after);
  std::set<std::string> paths;
  for (const auto& entry : left) {
    paths.insert(entry.first);
  }
  for (const auto& entry : right) {
    paths.insert(entry.first);
  }

  DiffResult result;
  std::vector<FieldDiff> removed;
  std::vector<FieldDiff> changed;
  std::vector<FieldDiff> added;
  for (const std::string& path : paths) {
    const auto left_it = left.find(path);
    const auto right_it = right.find(path);
    const bool in_left = left_it != left.end();
    const bool in_right = right_it != right.end();
    if (in_left && !in_right) {
      removed.push_back(FieldDiff{FieldChange::kRemoved, path, left_it->second, {}});
    } else if (!in_left && in_right) {
      added.push_back(FieldDiff{FieldChange::kAdded, path, {}, right_it->second});
    } else if (left_it->second != right_it->second) {
      changed.push_back(FieldDiff{FieldChange::kChanged, path, left_it->second,
                                   right_it->second});
    }
  }
  result.changes.reserve(removed.size() + changed.size() + added.size());
  result.changes.insert(result.changes.end(), removed.begin(), removed.end());
  result.changes.insert(result.changes.end(), changed.begin(), changed.end());
  result.changes.insert(result.changes.end(), added.begin(), added.end());
  return result;
}

DiffResult DiffFiles(const std::filesystem::path& before,
                     const std::filesystem::path& after) {
  const LoadResult left = LoadFile(before);
  if (!left.ok()) {
    DiffResult result;
    result.errors = left.errors;
    return result;
  }
  const LoadResult right = LoadFile(after);
  if (!right.ok()) {
    DiffResult result;
    result.errors = right.errors;
    return result;
  }
  return DiffDocuments(left.document, right.document);
}

std::string FormatDiff(const DiffResult& result) {
  if (result.changes.empty()) {
    return "no differences\n";
  }
  int removed = 0;
  int changed = 0;
  int added = 0;
  for (const FieldDiff& diff : result.changes) {
    switch (diff.change) {
      case FieldChange::kRemoved:
        ++removed;
        break;
      case FieldChange::kChanged:
        ++changed;
        break;
      case FieldChange::kAdded:
        ++added;
        break;
    }
  }
  std::ostringstream out;
  out << removed << " removed, " << changed << " changed, " << added
      << " added\n";
  for (const FieldDiff& diff : result.changes) {
    out << ChangeName(diff.change) << ' ' << diff.path << '\n';
    if (diff.change != FieldChange::kAdded) {
      out << "  old: " << diff.old_value << '\n';
    }
    if (diff.change != FieldChange::kRemoved) {
      out << "  new: " << diff.new_value << '\n';
    }
  }
  return out.str();
}

}  // namespace simconfig
