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
#include <unordered_map>

std::string _load_file(const std::string &path) {
  std::ifstream ifs(path);
  _fatal_error_if(!ifs.is_open(), "FATAL: Could not resolve path %s.\n",
                  path.c_str());
  std::ostringstream oss;
  oss << ifs.rdbuf();
  std::string file_ctx = oss.str();

  static const std::regex comment_pattern(R"(#[^\n]*)");
  file_ctx = std::regex_replace(file_ctx, comment_pattern, "");

  return file_ctx;
}

std::string _pp_resolve_includes(std::string &file_ctx,
                                 const std::string &currDir) {

  static const std::regex pattern(R"(\binclude\(([a-zA-Z0-9_/.]+)\)\n)");
  std::string output = file_ctx;
  std::smatch m;

  while (std::regex_search(output, m, pattern)) {
    std::string path = m[1].str();
    std::filesystem::path full_path = std::filesystem::path(currDir) / path;
    std::string included = _load_file(full_path);
    std::string next_dir = full_path.parent_path().string();
    included = _pp_resolve_includes(included, next_dir);
    output.replace(m.position(), m.length(), included);
  }

  return output;
}

std::string pp_resolve_includes(const std::string &path) {
  std::string file_ctx = _load_file(path);
  file_ctx = _pp_resolve_includes(
      file_ctx, std::filesystem::absolute(path).parent_path().string());
  return file_ctx;
}

void pp_resolve_defines(std::string &str) {
  const std::regex define_pattern(
      R"(\bdefine\(\s*([a-zA-Z_][a-zA-Z0-9_]*)\s*=\s*([^\n]+?)\s*\)\n)");
  std::smatch m;
  std::unordered_map<std::string, std::string> defines;

  std::string tmp = str;
  while (std::regex_search(tmp, m, define_pattern)) {
    defines[m[1].str()] = m[2].str();
    tmp.erase(m.position(), m.length());
  }

  for (auto &[key, val] : defines) {
    std::regex pattern(R"(\$\()" + key + R"(\))");
    tmp = std::regex_replace(tmp, pattern, val);
  }

  str = tmp;
}
