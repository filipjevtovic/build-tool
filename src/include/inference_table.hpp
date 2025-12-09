#pragma once

#include <string>
#include <unordered_map>

typedef struct {
  std::string compiler;
  std::string out_flag;
} expected_data_t;

const std::unordered_map<std::string, expected_data_t> inference_table = {
    {"c", {.compiler = "gcc", .out_flag = "-o"}},
    {"h", {.compiler = "gcc", .out_flag = "-o"}},
    {"cpp", {.compiler = "g++", .out_flag = "-o"}},
    {"hpp", {.compiler = "g++", .out_flag = "-o"}},
    {"l", {.compiler = "flex", .out_flag = ""}},
    {"rs", {.compiler = "rustc", .out_flag = "-o"}},
    {"java", {.compiler = "javac", .out_flag = "-d"}},
    {"o", {.compiler = "gcc", .out_flag = "-o"}}};
