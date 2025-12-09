#define _XOPEN_SOURCE 700
#include "include/definitions.hpp"
#include "include/err-handling.hpp"
#include "include/parser.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <linux/limits.h>
#include <queue>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#define MAX_CMD_LEN (256)
extern char **environ;

inline void reap_finished_tasks(std::vector<task_t> &tasks,
                                std::vector<std::vector<unsigned int>> &graph,
                                std::vector<unsigned int> &indeg,
                                std::vector<int> &curr_tasks,
                                std::vector<std::array<int, 2>> &socv,
                                long max_processes,
                                std::queue<unsigned int> &q);
inline void help();

bool inference_enabled = false;

int main(int argc, char *argv[]) {
  std::vector<task_t> tasks;
  std::vector<std::vector<unsigned int>> graph;
  std::vector<std::string> directives;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
      help();
    else if (strcmp(argv[i], "--infer") == 0 || strcmp(argv[i], "-i") == 0) {
      inference_enabled = true;
    } else {
      _fatal_error_if(create_tasks(argv[i], tasks, graph),
                      "FATAL: Could not parse %s.", argv[i]);
    }
  }
  if (tasks.size() == 0)
    _fatal_error_if(create_tasks("./rules.toml", tasks, graph) < 0,
                    "FATAL: Could not parse rules.toml.");

  std::vector<unsigned int> indeg(tasks.size(), 0);
  for (unsigned long i = 0; i < indeg.size(); i++)
    indeg[i] = tasks[i].dependencies.size();

  std::queue<unsigned int> q;
  for (unsigned long i = 0; i < indeg.size(); i++)
    if (indeg[i] == 0)
      q.push(i);

  std::vector<record_t> records;
  char *rpath = (char *)malloc(PATH_MAX);
  const char *home = getenv("HOME");
  if (!home || home[0] == '\0') {
    home = getenv("XDG_STATE_HOME");
    if (!home || home[0] == '\0')
      home = "/var/lib";
  }

  snprintf(rpath, PATH_MAX, "%s/.local/state/build-tool", home);
  try {
    std::filesystem::create_directories(rpath);
  } catch (const std::filesystem::filesystem_error &e) {
    _fatal_error_if(
        true, "FATAL: Could not access necessary resources for recordkeeping.");
  }

  auto _ = load_records(rpath, records, tasks);

  const long max_processes = sysconf(_SC_NPROCESSORS_ONLN) - 1;

  std::vector<int> curr_tasks(max_processes, -1);
  std::vector<std::array<int, 2>> socv(max_processes);

  while (!q.empty() || std::any_of(curr_tasks.begin(), curr_tasks.end(),
                                   [](int x) { return x != -1; })) {
    for (long i = 0; i < max_processes; i++) {
      if (curr_tasks[i] != -1)
        continue;
      if (q.empty())
        break;
      int index = q.front();
      q.pop();
      if (tasks[index].dependencies.empty()) {
        bool dirty = is_outdated(records, tasks[index]);
        for (auto adj : graph[index]) {
          indeg[adj]--;
          if (indeg[adj] == 0)
            q.push(adj);
          if (dirty)
            tasks[adj].should_recompile = true;
        }
        continue;
      }
      if (!tasks[index].should_recompile &&
          std::filesystem::exists(tasks[index].comp_unit)) {
        for (auto adj : graph[index]) {
          indeg[adj]--;
          if (indeg[adj] == 0)
            q.push(adj);
        }
        continue;
      }
      _fatal_error_if(socketpair(AF_UNIX, SOCK_STREAM, 0, socv[i].data()) < 0,
                      "FATAL: Couldn't establish IPC.");
      pid_t pid;
      _fatal_error_if((pid = fork()) < 0, "FATAL: Couldn't create process.");
      if (pid > 0) { // parent
        close(socv[i][1]);
        curr_tasks[i] = index;
        tasks[index].pid = pid;
        task_t task = tasks[index];
        char srcfiles[MAX_CMD_LEN >> 1] = {0};

        size_t used = 0;
        for (auto &src : task.dependencies) {
          size_t srclen = src.size();
          if (used + srclen + 1 >= sizeof(srcfiles))
            break;
          memcpy(srcfiles + used, src.c_str(), srclen);
          used += srclen;
          srcfiles[used++] = ' ';
        }
        if (used > 0)
          srcfiles[used - 1] = '\0';

        char cmd[MAX_CMD_LEN] = {0};
        snprintf(cmd, MAX_CMD_LEN, "%s %s %s %s %s", task.compiler.c_str(),
                 (task.flags.size() > 0) ? task.flags.c_str() : "", srcfiles,
                 task.out_flag.c_str(), task.comp_unit.c_str());

        ssize_t bytes_written = write(socv[i][0], cmd, strlen(cmd));
        _fatal_error_if(bytes_written < 0, "FATAL: Couldn't write to socket.");
      } else { // child
        close(socv[i][0]);
        char cmd[MAX_CMD_LEN] = {0};
        ssize_t bytes_read = read(socv[i][1], cmd, MAX_CMD_LEN - 1);
        if (bytes_read < 0)
          _exit(127);
        cmd[bytes_read] = '\0';

        std::vector<char *> arguments;
        char *tmp = strdup(cmd);
        char *tok = strtok(tmp, " ");
        while (tok) {
          arguments.push_back(tok);
          tok = strtok(NULL, " ");
        }
        arguments.push_back(NULL);

        fprintf(stderr, "%s\n", cmd);

        if (execvp(arguments[0], arguments.data()) < 0) {
          fprintf(stderr, "Failed to run task in child.\n");
          _exit(127);
        }
        free(tmp);
      }
    }

    reap_finished_tasks(tasks, graph, indeg, curr_tasks, socv, max_processes,
                        q);

    usleep(5000);
  }

  _ = update_records(rpath, records);
  free(rpath);
}

inline void reap_finished_tasks(std::vector<task_t> &tasks,
                                std::vector<std::vector<unsigned int>> &graph,
                                std::vector<unsigned int> &indeg,
                                std::vector<int> &curr_tasks,
                                std::vector<std::array<int, 2>> &socv,
                                long max_processes,
                                std::queue<unsigned int> &q) {
  for (long i = 0; i < max_processes; i++) {
    int status;
    int index = curr_tasks[i];
    if (index != -1) {
      pid_t tmp = waitpid(tasks[index].pid, &status, WNOHANG);
      _fatal_error_if(
          tmp < 0,
          "FATAL: An error occured while waiting for process to finish.");
      if (tmp == tasks[index].pid && WIFEXITED(status)) {
        if (WEXITSTATUS(status)) {
          char errmsg[1024];
          ssize_t bytes_read = read(socv[i][0], errmsg, sizeof(errmsg));
          if (bytes_read > 0)
            errmsg[bytes_read] = '\0';
          _fatal_error_if(true, "%s\n", errmsg);
        } else {
          for (long adj : graph[index]) {
            if (tasks[index].should_recompile)
              tasks[adj].should_recompile = true;
            indeg[adj]--;
            if (indeg[adj] == 0)
              q.push(adj);
          }
        }
        curr_tasks[i] = -1;
      }
    }
  }
}

inline void help() {
  fprintf(stdout, "buildt\nUsage: buildt [FILE]\nBuilds a project based on \
rules given in (expanded) toml format.\n\nWhen no FILE is specified, reads rules.toml\
 in the current working directory.\n");
  exit(EXIT_SUCCESS);
}
