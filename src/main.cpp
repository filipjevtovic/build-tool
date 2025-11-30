#define _XOPEN_SOURCE 500
#include "include/definitions.hpp"
#include "include/err-handling.hpp"
#include "include/parser.hpp"
#include <cstdio>
#include <fcntl.h>
#include <iostream>
#include <ostream>
#include <queue>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char **environ;

int main() {
  // currently assuming program is running in dir where rules.toml is.
  std::vector<task_t> tasks;
  std::vector<std::vector<unsigned int>> graph;
  std::vector<std::string> directives;
  _fatal_error_if(create_tasks("./rules.toml", tasks, graph, directives) < 0,
                  "FATAL: could not parse rules.toml.");

  std::vector<unsigned int> indeg(tasks.size(), 0);
  for (unsigned long i = 0; i < indeg.size(); i++)
    indeg[i] = tasks[i].dependencies.size();

  size_t num_of_leaves = 0;
  std::queue<unsigned int> q;
  for (unsigned long i = 0; i < indeg.size(); i++)
    if (indeg[i] == 0) {
      q.push(i);
      num_of_leaves++;
    }

  std::vector<record_t> records;

  // pids...

  _fatal_error_if(num_of_leaves == 0,
                  "FATAL: Build graph has a directed cycle.");
  while (!q.empty()) {
    int index = q.front();
    q.pop();
    std::cout << "ran: " << tasks[index].comp_unit << std::endl;
    if (num_of_leaves > 0) {
      num_of_leaves--;
      if (is_outdated(records, tasks[index]))
        for (auto adj : graph[index])
          tasks[adj].should_recompile = true;
    }
    for (auto adj : graph[index]) {
      if (tasks[index].should_recompile)
        tasks[adj].should_recompile = true;
      indeg[adj]--;
      if (indeg[adj] == 0)
        q.push(adj);
    }
  }
}
