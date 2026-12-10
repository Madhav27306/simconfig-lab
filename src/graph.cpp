#include "simconfig/graph.hpp"

#include "simconfig/layers.hpp"

#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>

namespace simconfig {
namespace {

std::string EscapeDot(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char ch : text) {
    if (ch == '\\' || ch == '"') {
      out.push_back('\\');
      out.push_back(ch);
    } else if (ch == '\n') {
      out += "\\n";
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

std::string FileId(const std::filesystem::path& path) {
  return "file:" + path.generic_string();
}

std::string ActorId(std::string_view id) {
  return "actor:" + std::string(id);
}

std::string RouteId(std::string_view id) {
  return "route:" + std::string(id);
}

std::string SensorSetId(std::string_view id) {
  return "sensor_set:" + std::string(id);
}

void EmitNode(std::ostream& out, std::string_view id, std::string_view label,
              const char* shape) {
  out << "  \"" << EscapeDot(id) << "\" [label=\"" << EscapeDot(label)
      << "\", shape=" << shape << "];\n";
}

void EmitEdge(std::ostream& out, std::string_view from, std::string_view to,
              const char* label) {
  out << "  \"" << EscapeDot(from) << "\" -> \"" << EscapeDot(to)
      << "\" [label=\"" << label << "\"];\n";
}

std::string FormatDot(const LayeredResult& resolved) {
  std::ostringstream out;
  out << "digraph simconfig {\n";
  out << "  rankdir=LR;\n";

  const v1::Scenario& scenario = resolved.document.scenario();
  for (const AppliedLayer& layer : resolved.applied) {
    EmitNode(out, FileId(layer.path), layer.path.filename().string(), "note");
  }
  for (const v1::Actor& actor : scenario.actors()) {
    if (!actor.id().empty()) {
      EmitNode(out, ActorId(actor.id()), "actor " + std::string(actor.id()),
               "box");
    }
  }
  for (const v1::Route& route : scenario.routes()) {
    if (!route.id().empty()) {
      EmitNode(out, RouteId(route.id()), "route " + std::string(route.id()),
               "box");
    }
  }
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    if (!sensor_set.id().empty()) {
      EmitNode(out, SensorSetId(sensor_set.id()),
               "sensor set " + std::string(sensor_set.id()), "box");
    }
  }

  std::size_t scenario_index = resolved.applied.size();
  std::size_t local_index = resolved.applied.size();
  for (std::size_t i = 0; i < resolved.applied.size(); ++i) {
    if (resolved.applied[i].layer == ConfigLayer::kScenario) {
      scenario_index = i;
    } else if (resolved.applied[i].layer == ConfigLayer::kLocal) {
      local_index = i;
    }
  }
  if (scenario_index < resolved.applied.size()) {
    for (std::size_t i = 1; i <= scenario_index; ++i) {
      EmitEdge(out, FileId(resolved.applied[i].path),
               FileId(resolved.applied[i - 1].path), "extends");
    }
    if (local_index < resolved.applied.size()) {
      EmitEdge(out, FileId(resolved.applied[scenario_index].path),
               FileId(resolved.applied[local_index].path), "local");
    }
  }
  for (const v1::Actor& actor : scenario.actors()) {
    if (!actor.id().empty() && actor.has_route_id() && !actor.route_id().empty()) {
      EmitEdge(out, ActorId(actor.id()), RouteId(actor.route_id()), "route");
    }
  }
  for (const v1::SensorSet& sensor_set : scenario.sensor_sets()) {
    if (!sensor_set.id().empty() && sensor_set.has_attached_actor_id() &&
        !sensor_set.attached_actor_id().empty()) {
      EmitEdge(out, SensorSetId(sensor_set.id()),
               ActorId(sensor_set.attached_actor_id()), "attached");
    }
  }

  out << "}\n";
  return out.str();
}

}  // namespace

std::string GraphResult::message() const {
  std::ostringstream out;
  for (std::size_t i = 0; i < errors.size(); ++i) {
    if (i != 0) {
      out << '\n';
    }
    out << errors[i];
  }
  return out.str();
}

GraphResult GraphFile(const std::filesystem::path& config,
                      const std::filesystem::path& local) {
  const LayeredResult resolved = ResolveScenario(config, local);
  GraphResult result;
  if (!resolved.ok()) {
    result.errors = resolved.errors;
    return result;
  }
  result.dot = FormatDot(resolved);
  return result;
}

}  // namespace simconfig
