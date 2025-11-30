#define _XOPEN_SOUCE 700
#include "include/definitions.hpp"
#include "include/err-handling.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <openssl/sha.h>
#include <sys/stat.h>

void hash(const char *name, unsigned char H[SHA256_DIGEST_LENGTH]) {
  FILE *f = fopen(name, "rb");
  _fatal_error_if(!f, "FATAL: Cannot access source file %s.", name);

  SHA256_CTX ctx;
  unsigned char buff[4096];
  size_t bytes_read;

  SHA256_Init(&ctx);
  while ((bytes_read = fread(buff, 1, sizeof(buff), f)) != 0)
    SHA256_Update(&ctx, buff, bytes_read);
  SHA256_Final(H, &ctx);
  fclose(f);
}

bool is_outdated(std::vector<record_t> &records, task_t task) {
  const char *name = task.comp_unit.c_str();
  struct stat f_info;
  errno = 0;
  _fatal_error_if(stat(name, &f_info) < 0 && (errno == ENOENT),
                  "FATAL: Source file %s does not exist.", name);

  auto record =
      std::find_if(records.begin(), records.end(),
                   [&](const record_t &r) { return r.file == task.comp_unit; });

  if (record == records.end()) {
    unsigned char H[SHA256_DIGEST_LENGTH];
    hash(name, H);
    record_t new_record = {
        .file = task.comp_unit, .modtime = f_info.st_mtime, .hash = {0}};
    memcpy(new_record.hash, H, SHA256_DIGEST_LENGTH);
    records.push_back(new_record);
    return true;
  }

  bool dirty = false;

  if (record->modtime < f_info.st_mtime) {
    record->modtime = f_info.st_mtime;
    dirty = true;
  }

  unsigned char H[SHA256_DIGEST_LENGTH];
  hash(name, H);
  if (memcmp(H, record->hash, SHA256_DIGEST_LENGTH) != 0) {
    memcpy(record->hash, H, SHA256_DIGEST_LENGTH);
    dirty = true;
  }

  return dirty;
}
