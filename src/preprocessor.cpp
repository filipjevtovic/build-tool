#include "include/preprocessor.hpp"
#include "include/err-handling.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <ostream>
#include <regex>
#include <sstream>
#include <string>
#include <sys/stat.h>

std::string load_file(const std::string &path) {
  std::ifstream ifs(path);
  _fatal_error_if(!ifs.is_open(), "FATAL: Could not resolve path %s.\n",
                  path.c_str());
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return oss.str();
}

std::string pp_resolve_includes(std::string &file_ctx,
                                const std::string &currDir) {

  static const std::regex pattern(R"(\binclude\(([a-zA-Z0-9_/.]+)\)\n)");
  std::string output = file_ctx;
  std::smatch m;

  while (std::regex_search(output, m, pattern)) {
    std::string path = m[1].str();
    std::filesystem::path full_path = std::filesystem::path(currDir) / path;
    std::string included = load_file(full_path);
    std::string next_dir = full_path.parent_path().string();
    included = pp_resolve_includes(included, next_dir);
    output.replace(m.position(), m.length(), included);
  }

  return output;
}
