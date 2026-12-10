#include "simconfig/loader.hpp"
#include "simconfig/summary.hpp"

#include <iostream>
#include <string>

namespace {

void PrintUsage(std::ostream& out) {
  out << "Usage: simcfg summary <config.textproto|config.json>\n"
         "       simcfg <config.textproto|config.json>\n"
         "\n"
         "Load a simulation scenario, resolve its extends chain, and print\n"
         "a human-readable summary.\n"
         "\n"
         "Exit codes: 0 success, 1 load or validation error, 2 usage error.\n";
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

  std::string path;
  if (argc == 2) {
    path = first;
  } else if (argc == 3 && first == "summary") {
    path = argv[2];
  } else {
    PrintUsage(std::cerr);
    return 2;
  }

  const simconfig::LoadResult result = simconfig::LoadFile(path);
  if (!result.ok()) {
    std::cerr << "simcfg: failed to load " << path << '\n';
    for (const std::string& error : result.errors) {
      std::cerr << "  " << error << '\n';
    }
    return 1;
  }

  std::cout << simconfig::FormatSummary(result.document, result.sources);
  return 0;
}
