#include "include/preprocessor.hpp"
#include "include/err-handling.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <ostream>
#include <regex>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

std::string preprocess(const std::string &path) {
  auto expanded = pp_resolve_includes(path);
  pp_resolve_defines(expanded);
  pp_resolve_requires(expanded);
  return expanded;
}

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

void pp_resolve_requires(std::string &str) {
  const std::regex require_pattern(
      R"(\brequire\(\s*([a-zA-Z0-9_+/.-]+)\s*\)\n)");
  std::vector<std::string> modules;
  std::string output = str;
  std::smatch m;
  while (std::regex_search(output, m, require_pattern)) {
    modules.push_back(m[1].str());
    output.erase(m.position(), m.length());
  }

  static const std::string pkgconfig_base = "pkg-config --exists ";

  for (auto module : modules) {
    bool exists = false;

    std::string command = pkgconfig_base + module;
    if (system(command.c_str()) == 0)
      exists = true;
    if (!exists) {
      // specify in form it's used in code (for example: require(stdio.h))
      for (auto &dir : INCLUDE_DIRS) {
        auto p = std::filesystem::path(dir) / module;
        if (std::filesystem::exists(p))
          exists = true;
      }
    }
    if (!exists) {
      // same here (for example require(libc.so))
      for (auto &dir : LIB_DIRS) {
        auto tmp = std::filesystem::path(dir) / module;
        if (std::filesystem::exists(tmp))
          exists = true;
      }
    }

    if (!exists) {
      if (isatty(STDOUT_FILENO))
        fprintf(stdout,
                "\x1b[31mbuildt require:\x1b[0m package %s not found.\n",
                module.c_str());
      else
        fprintf(stdout, "buildt require: package %s not found.\n",
                module.c_str());
      exit(EXIT_FAILURE);
    }
  }

  str = output;
}
