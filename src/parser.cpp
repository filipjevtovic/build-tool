#include "include/parser.hpp"
#include "include/definitions.hpp"
#include "include/inference_table.hpp"
#include "include/preprocessor.hpp"
#include "include/toml.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <openssl/sha.h>
#include <ostream>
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
                std::unordered_map<std::string, unsigned int> &mp) {

  std::string path_as_string{path};
  std::string file_ctx = preprocess(path_as_string);

  toml::table tbl = toml::parse(file_ctx);

  // first: identify all unique compilation units
  std::unordered_set<std::string> unique_units;
  for (auto &&[key, value] : tbl) {
    if (!value.is_table())
      continue;

    unique_units.insert(std::string{key.str()});

    const toml::table &t = *value.as_table();
    if (t["dependencies"].is_array()) {
      if (auto arr = t["dependencies"].as_array())
        for (auto &&elem : *arr) {
          if (auto s = elem.value<std::string>())
            unique_units.insert(std::string{*s});
        }
    } else if (auto s = t["dependencies"].value<std::string>())
      unique_units.insert(std::string{*s});
  }

  // second: assign unique ids
  unsigned int id = 0;
  for (auto &unit : unique_units)
    mp[unit] = id++;
  tasks.resize(unique_units.size());

  // third: initialize tasks
  for (auto &&[key, value] : tbl) {
    if (!value.is_table())
      continue;

    task_t task;
    task.comp_unit = key.str();

    task.pid = 0;

    const toml::table &t = *value.as_table();

    if (auto v = t["compiler"].value<std::string>())
      task.compiler = *v;
    if (auto v = t["flags"].value<std::string>())
      task.flags = *v;
    if (auto v = t["out_flag"].value<std::string>())
      task.out_flag = *v;
    if (t["dependencies"].is_array()) {
      if (auto arr = t["dependencies"].as_array())
        for (auto &&elem : *arr)
          if (auto s = elem.value<std::string>())
            task.dependencies.push_back(*s);
    } else if (auto s = t["dependencies"].value<std::string>())
      task.dependencies.push_back(*s);

    task.should_recompile = false;

    tasks[mp[task.comp_unit]] = task;
  }
  for (auto &unit : unique_units) {
    unsigned int i = mp[unit];
    if (tasks[i].comp_unit.empty()) {
      tasks[i].comp_unit = unit;
      tasks[i].pid = 0;
      tasks[i].compiler = "";
      tasks[i].flags = "";
      tasks[i].out_flag = "";
      tasks[i].dependencies = std::vector<std::string>{};
    }
  }

  if (inference_enabled) {
    for (auto &task : tasks) {
      if (task.dependencies.size() == 0)
        continue;
      auto pos = task.dependencies[0].rfind('.');
      if (pos == std::string::npos)
        continue;
      std::string ext = task.dependencies[0].substr(pos + 1);
      auto autofill = inference_table.find(ext);
      if (task.compiler.size() == 0 && autofill != inference_table.end())
        task.compiler = autofill->second.compiler;
      if (task.out_flag.size() == 0 && autofill != inference_table.end())
        task.out_flag = autofill->second.out_flag;
    }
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
                 std::vector<std::vector<unsigned int>> &graph) {
  std::unordered_map<std::string, unsigned int> mp;
  int retval = parse_rules(path, tasks, mp);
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
    if (f.fail())
      return -1;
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
  if (fd < 0 || records.size() == 0) {
    free(fpath);
    return -1;
  }

  char buff[SHA256_DIGEST_LENGTH];
  ssize_t bytes_read = 0;
  long unsigned int i = 0;
  while (i < records.size() &&
         (bytes_read = read(fd, buff, SHA256_DIGEST_LENGTH)) > 0)
    memcpy(records[i++].hash, buff, SHA256_DIGEST_LENGTH);

  free(fpath);
  return 0;
}

int load_records(const char *path, std::vector<record_t> &records,
                 std::vector<task_t> &tasks) {
  int retval = parse_timestamps(path, records);
  if (retval < 0)
    return -1;
  retval = parse_hashes(path, records);
  if (retval < 0)
    return -1;
  std::unordered_set<std::string> curr_units;
  for (const auto &task : tasks)
    curr_units.insert(task.comp_unit);

  auto it =
      std::remove_if(records.begin(), records.end(), [&](const record_t &r) {
        return curr_units.find(r.file) == curr_units.end();
      });

  records.erase(it, records.end());
  return 0;
}

int update_records(const char *path, std::vector<record_t> &records) {
  char *meta_path = (char *)malloc(strlen(path) + 7);
  sprintf(meta_path, "%s/.meta", path);
  std::ofstream f(std::string{meta_path}, std::ios::out | std::ios::trunc);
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
    if (bytes_wrote < SHA256_DIGEST_LENGTH) {
      free(meta_path);
      free(hash_path);
      close(fd);
      return -1;
    }
  }

  free(meta_path);
  free(hash_path);
  close(fd);
  return 0;
}
