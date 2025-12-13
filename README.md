# Build Tool

A simple build system for Linux written in C/C++ that uses rules defined in TOML format,
with additional custom directives for build configuration and dependency
handling.

## Main Features

- Parallel task execution
- Dependency resolution via Kahn's algorithm
- Build rules defined in TOML format with directives:
  - `include(...)` - imports another TOML file
  - `define(...)` - defines a variable that is expanded by $(variable_name)
  - `require(...)` - checks for existence of static/dynamic libraries
- Incremental builds via timestamps and SHA256 hashing

## Requirements

- C++17-compatible compiler
- OpenSSL development libraries (`libcrypto`)

## Usage

./buildt [options...] [build-rules]
- Default file name is rules.toml, unless another rules file is specified.
- (Currently) supported options:
  - *-i* / *--infer*  Infer the compiler and flag that specifies the output based on the file extension

## Third-party

- This project uses *toml++* library (MIT license, source: https://marzer.github.io/tomlplusplus/)
