#include "include/parser.hpp"
#include "include/definitions.hpp"
#include "include/toml.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <openssl/sha.h>
#include <regex>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Parses the rules.toml file by stripping the directives and passing the rest
// to toml++.
int parse_rules(const char *path, std::vector<task_t> &tasks,
                std::vector<std::string> &directives,
                std::unordered_map<std::string, unsigned int> &mp) {
  std::ifstream f(std::string{path});
  if (!f.is_open())
    return -1;
  std::string file_ctx;
  f.seekg(0, std::ios::end);
  file_ctx.reserve(f.tellg());
  f.seekg(0, std::ios::beg);
  file_ctx.assign(std::istreambuf_iterator<char>(f),
                  std::istreambuf_iterator<char>());

  std::regex pattern(R"(\w+\(\w*(=\w+)?\))");
  for (std::sregex_iterator it(file_ctx.begin(), file_ctx.end(), pattern), end;
       it != end; ++it)
    directives.push_back(it->str());
  file_ctx = std::regex_replace(file_ctx, pattern, "");

  printf("%s\n", file_ctx.c_str());

  toml::table tbl = toml::parse(file_ctx);
  unsigned int id = 0;
  std::unordered_set<std::string> targets;
  std::unordered_set<std::string> deps;

  for (auto &&[key, value] : tbl) {
    if (!value.is_table())
      continue; //?

    const toml::table &t = *value.as_table();
    task_t task;
    task.comp_unit = key.str();
    if (mp.find(task.comp_unit) == mp.end())
      mp[task.comp_unit] = id++;
    if (deps.find(task.comp_unit) != deps.end())
      deps.erase(task.comp_unit);
    targets.insert(task.comp_unit);

    if (auto v = t["compiler"].value<std::string>())
      task.compiler = *v;
    if (auto v = t["flags"].value<std::string>())
      task.flags = *v;
    if (auto arr = t["dependencies"].as_array()) {
      for (auto &&elem : *arr) {
        if (auto s = elem.value<std::string>()) {
          task.dependencies.push_back(*s);
          if (mp.find(*s) == mp.end()) {
            mp[*s] = id++;
            deps.insert(*s);
          }
        }
      }
    }
    if (auto v = t["outflag"].value<std::string>())
      task.out_flag = *v;
    task.should_recompile = false;
    task.pid = 0;

    tasks.push_back(task);
  }

  for (auto dep : deps) {
    if (targets.count(dep))
      continue;
    task_t task = {.comp_unit = dep,
                   .pid = 0,
                   .compiler = "",
                   .flags = "",
                   .out_flag = "",
                   .dependencies = std::vector<std::string>(),
                   .should_recompile = false};
    tasks.push_back(task);
  }
  return 0;
}

int build_graph(std::vector<task_t> &tasks,
                std::vector<std::vector<unsigned int>> &graph,
                std::unordered_map<std::string, unsigned int> &mp) {
  graph.resize(mp.size());
  for (task_t t : tasks) {
    for (std::string dep : t.dependencies)
      graph[mp[dep]].push_back(mp[t.comp_unit]);
  }
  return 0;
}

int create_tasks(const char *path, std::vector<task_t> &tasks,
                 std::vector<std::vector<unsigned int>> &graph,
                 std::vector<std::string> &directives) {
  std::unordered_map<std::string, unsigned int> mp;
  int retval = parse_rules(path, tasks, directives, mp);
  if (retval < 0)
    return retval;
  retval = build_graph(tasks, graph, mp);
  return retval;
}

int parse_timestamps(const char *path, std::vector<record_t> &records) {
  char *fpath = (char *)malloc(strlen(path) + 7);
  sprintf(fpath, "%s/.meta", path);
  std::ifstream f(std::string{fpath});
  if (!f.is_open()) {
    free(fpath);
    return -1;
  }

  record_t new_record;
  std::string timestr;
  while (f >> new_record.file >> timestr) {
    new_record.modtime = (time_t)atoll(timestr.c_str());
    records.push_back(new_record);
  }

  free(fpath);
  return 0;
}

int parse_hashes(const char *path, std::vector<record_t> &records) {
  char *fpath = (char *)malloc(strlen(path) + 9);
  sprintf(fpath, "%s/.hashes", path);
  int fd = open(fpath, O_RDONLY);
  if (fd < 0) {
    free(fpath);
    return fd;
  }

  assert(records.size() > 0);

  char buff[SHA256_DIGEST_LENGTH];
  ssize_t bytes_read = 0;
  long unsigned int i = 0;
  while (i < records.size() &&
         (bytes_read = read(fd, buff, SHA256_DIGEST_LENGTH)) > 0)
    memcpy(records[i++].hash, buff, SHA256_DIGEST_LENGTH);

  free(fpath);
  return 0;
}

int update_records(const char *path, std::vector<record_t> &records) {
  char *meta_path = (char *)malloc(strlen(path) + 7);
  sprintf(meta_path, "%s/.meta", path);
  std::ofstream f(std::string{meta_path});
  if (!f.is_open()) {
    free(meta_path);
    return -1;
  }

  char *hash_path = (char *)malloc(strlen(path) + 9);
  sprintf(hash_path, "%s/.hashes", path);
  int fd = open(hash_path, O_RDWR | O_CREAT | O_TRUNC, 0755);
  if (fd < 0) {
    free(meta_path);
    free(hash_path);
    return fd;
  }

  ssize_t bytes_wrote = 0;
  for (record_t record : records) {
    f << record.file << " " << record.modtime << std::endl;
    bytes_wrote = write(fd, record.hash, SHA256_DIGEST_LENGTH);
    if (bytes_wrote < SHA256_DIGEST_LENGTH)
      return -1;
  }

  free(meta_path);
  free(hash_path);
  return 0;
}
