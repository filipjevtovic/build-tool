#pragma once
#include "definitions.hpp"
#include <vector>

extern bool inference_enabled;

int create_tasks(const char *path, std::vector<task_t> &tasks,
                 std::vector<std::vector<unsigned int>> &graph);

int load_records(const char *path, std::vector<record_t> &records,
                 std::vector<task_t> &tasks);

int update_records(const char *path, std::vector<record_t> &records);
