#pragma once

#include <string>
#include <vector>

std::string preprocess(const std::string &path);

std::string pp_resolve_includes(const std::string &path);
void pp_resolve_defines(std::string &str);
void pp_resolve_requires(std::string &str);

static const std::vector<std::string> INCLUDE_DIRS = {"/usr/include",
                                                      "/usr/local/include"};
static const std::vector<std::string> LIB_DIRS = {
    "/lib", "/usr/lib", "/usr/lib32", "/usr/lib64", "/usr/local/lib"};
