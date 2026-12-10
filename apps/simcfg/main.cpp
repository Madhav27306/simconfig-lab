#include "simconfig/diff.hpp"
#include "simconfig/graph.hpp"
#include "simconfig/layers.hpp"
#include "simconfig/loader.hpp"
#include "simconfig/summary.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

void PrintUsage(std::ostream& out) {
  out << "Usage: simcfg summary <config.textproto|config.json>\n"
         "       simcfg <config.textproto|config.json>\n"
         "       simcfg inspect --base <base> --scenario <scenario> [--local <local>]\n"
         "       simcfg inspect <scenario> [--local <local>]\n"
         "       simcfg diff <before> <after>\n"
         "       simcfg graph <config> [--local <local>]\n"
         "\n"
         "summary loads a scenario, follows extends, and prints a human-readable\n"
         "report. inspect resolves base, then scenario, then local, and prints\n"
         "each effective value with the layer and file it came from.\n"
         "diff compares two resolved configs field by field.\n"
         "graph prints a Graphviz DOT dependency graph.\n"
         "\n"
         "Exit codes: 0 success, 1 load or validation error, 2 usage error.\n";
}

int PrintErrors(const std::string& heading,
                const std::vector<std::string>& errors) {
  std::cerr << heading << '\n';
  for (const std::string& error : errors) {
    std::cerr << "  " << error << '\n';
  }
  return 1;
}

int RunSummary(const std::string& path) {
  const simconfig::LoadResult result = simconfig::LoadFile(path);
  if (!result.ok()) {
    return PrintErrors("simcfg: failed to load " + path, result.errors);
  }
  std::cout << simconfig::FormatSummary(result.document, result.sources);
  return 0;
}

int RunInspect(int argc, char** argv) {
  std::string base;
  std::string scenario;
  std::string local;
  bool saw_base = false;
  bool saw_scenario = false;
  std::vector<std::string> positional;
  for (int i = 0; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      PrintUsage(std::cout);
      return 0;
    }
    const bool takes_value =
        arg == "--base" || arg == "--scenario" || arg == "--local";
    if (takes_value) {
      if (i + 1 >= argc) {
        PrintUsage(std::cerr);
        return 2;
      }
      const std::string value = argv[++i];
      if (arg == "--base") {
        base = value;
        saw_base = true;
      } else if (arg == "--scenario") {
        scenario = value;
        saw_scenario = true;
      } else {
        local = value;
      }
      continue;
    }
    if (!arg.empty() && arg[0] == '-') {
      PrintUsage(std::cerr);
      return 2;
    }
    positional.push_back(arg);
  }

  simconfig::LayeredResult result;
  if (saw_base || saw_scenario) {
    if (!saw_base || !saw_scenario || !positional.empty()) {
      PrintUsage(std::cerr);
      return 2;
    }
    result = simconfig::ResolveLayers(base, scenario, local);
  } else if (positional.size() == 1) {
    result = simconfig::ResolveScenario(positional[0], local);
  } else {
    PrintUsage(std::cerr);
    return 2;
  }

  if (!result.ok()) {
    return PrintErrors("simcfg: failed to inspect configuration", result.errors);
  }
  std::cout << simconfig::FormatInspection(result);
  return 0;
}

int RunDiff(int argc, char** argv) {
  std::vector<std::string> positional;
  for (int i = 0; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      PrintUsage(std::cout);
      return 0;
    }
    if (!arg.empty() && arg[0] == '-') {
      PrintUsage(std::cerr);
      return 2;
    }
    positional.push_back(arg);
  }
  if (positional.size() != 2) {
    PrintUsage(std::cerr);
    return 2;
  }
  const simconfig::DiffResult result =
      simconfig::DiffFiles(positional[0], positional[1]);
  if (!result.ok()) {
    return PrintErrors("simcfg: failed to diff configuration", result.errors);
  }
  std::cout << simconfig::FormatDiff(result);
  return 0;
}

int RunGraph(int argc, char** argv) {
  std::string local;
  std::vector<std::string> positional;
  for (int i = 0; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      PrintUsage(std::cout);
      return 0;
    }
    if (arg == "--local") {
      if (i + 1 >= argc) {
        PrintUsage(std::cerr);
        return 2;
      }
      local = argv[++i];
      continue;
    }
    if (!arg.empty() && arg[0] == '-') {
      PrintUsage(std::cerr);
      return 2;
    }
    positional.push_back(arg);
  }
  if (positional.size() != 1) {
    PrintUsage(std::cerr);
    return 2;
  }
  const simconfig::GraphResult result =
      simconfig::GraphFile(positional[0], local);
  if (!result.ok()) {
    return PrintErrors("simcfg: failed to graph configuration", result.errors);
  }
  std::cout << result.dot;
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    PrintUsage(std::cerr);
    return 2;
  }

  const std::string first = argv[1];
  if (first == "-h" || first == "--help" || first == "help") {
    PrintUsage(std::cout);
    return 0;
  }
  if (first == "inspect") {
    return RunInspect(argc - 2, argv + 2);
  }
  if (first == "diff") {
    return RunDiff(argc - 2, argv + 2);
  }
  if (first == "graph") {
    return RunGraph(argc - 2, argv + 2);
  }
  if (first == "summary") {
    if (argc != 3) {
      PrintUsage(std::cerr);
      return 2;
    }
    return RunSummary(argv[2]);
  }
  if (argc == 2) {
    return RunSummary(first);
  }
  PrintUsage(std::cerr);
  return 2;
}
