#pragma once

#include <iostream>
#include <openssl/sha.h>
#include <sys/types.h>
#include <vector>

typedef unsigned long ID_t;

typedef struct {
  ID_t id;
  std::string comp_unit;
  pid_t pid;
  std::string compiler;
  std::string flags;
  std::vector<ID_t> dependencies;
  bool should_recompile;
} task_t;

typedef struct {
  std::string file;
  time_t modtime;
  unsigned char hash[SHA256_DIGEST_LENGTH];
} record_t;

bool is_outdated(std::vector<record_t> record, task_t task);
