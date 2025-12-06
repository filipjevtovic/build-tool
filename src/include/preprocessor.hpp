#pragma once

#include <string>

std::string pp_resolve_includes(std::string &file_ctx,
                                const std::string &currDir);
std::string load_file(const std::string &path);
