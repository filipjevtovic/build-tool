#pragma once
#include "definitions.hpp"
#include <vector>

int create_tasks(const char *path, std::vector<task_t> &tasks,
                 std::vector<std::vector<unsigned int>> &graph,
                 std::vector<std::string> &directives);

// int parse_timestamps(const char *path, std::vector<record_t> &records);
// int parse_hashes(const char *path, std::vector<record_t> &records);
int load_records(const char *path, std::vector<record_t> &records,
                 std::vector<task_t> &tasks);

int update_records(const char *path, std::vector<record_t> &records);
