#pragma once

#include <openssl/sha.h>
#include <string>
#include <sys/types.h>
#include <vector>

typedef struct {
  std::string comp_unit;
  pid_t pid;
  std::string compiler;
  std::string flags;
  std::string out_flag;
  std::vector<unsigned int> dependencies;
  bool should_recompile;
} task_t;

typedef struct {
  std::string file;
  time_t modtime;
  unsigned char hash[SHA256_DIGEST_LENGTH];
} record_t;

bool is_outdated(std::vector<record_t> &record, task_t task);

// TODO: compiler and output flag inference...
