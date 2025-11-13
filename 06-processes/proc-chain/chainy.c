#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/wait.h>

enum {
    MAX_ARGS_COUNT = 256,
    MAX_CHAIN_LINKS_COUNT = 256
};

typedef struct {
    char* command;
    uint64_t argc;
    char* argv[MAX_ARGS_COUNT];
} chain_link_t;

typedef struct {
    uint64_t chain_links_count;
    chain_link_t chain_links[MAX_CHAIN_LINKS_COUNT];
} chain_t;

void swap(int* a, int* b) {
  int tmp = *a;
  *a = *b;
  *b = tmp;
}

void run_chain(chain_t* chain) {
  if (chain->chain_links_count == 0) { return; }
  if (chain->chain_links_count == 1) {
    char* argv[chain->chain_links[0].argc + 2];
    argv[0] = chain->chain_links[0].command;
    memcpy(argv + 1, chain->chain_links[0].argv,
           chain->chain_links[0].argc * sizeof(char*));
    argv[chain->chain_links[0].argc + 1] = NULL;

    execvp(chain->chain_links[0].command, argv);
    perror("execvp");
    return;
  }

//  int fd[2]; // fd[i + 1] ---> fd[i]
//  if (pipe(fd) == -1) {
//    perror("pipe");
//    exit(1);
//  }
  int fd[2 * (chain->chain_links_count - 1)];
  for (uint64_t i = 0; i < 2 * (chain->chain_links_count - 1); i += 2) {
    if (pipe(fd + i) == -1) {
      perror("pipe");
      exit(1);
    }
    swap(fd + i, fd + i + 1);
  }

  for (uint64_t i = 0; i < chain->chain_links_count; ++i) {
    pid_t proc_id = fork();

    if (proc_id == -1) {
      perror("fork");
      exit(1);
    }

    if (proc_id == 0) {
      if (i == 0) {
        dup2(fd[0], STDOUT_FILENO);
        for (uint64_t j = 0; j < 2 * (chain->chain_links_count - 1); ++j) {
          close(fd[j]);
        }
        ///////////

        char* argv[chain->chain_links[i].argc + 2];
        argv[0] = chain->chain_links[i].command;
        memcpy(argv + 1, chain->chain_links[i].argv,
               chain->chain_links[i].argc * sizeof(char*));
        argv[chain->chain_links[i].argc + 1] = NULL;

        execvp(chain->chain_links[i].command, argv);
        perror("execvp");
        return;
      }

      if (i == chain->chain_links_count - 1) {
        dup2(fd[2 * (chain->chain_links_count - 1) - 1], STDIN_FILENO);
        for (uint64_t j = 0; j < 2 * (chain->chain_links_count - 1); ++j) {
          close(fd[j]);
        }

        ///////////

        char* argv[chain->chain_links[i].argc + 2];
        argv[0] = chain->chain_links[i].command;
        memcpy(argv + 1, chain->chain_links[i].argv,
               chain->chain_links[i].argc * sizeof(char*));
        argv[chain->chain_links[i].argc + 1] = NULL;

        execvp(chain->chain_links[i].command, argv);
        perror("execvp");
        return;
      }

      dup2(fd[i * 2], STDOUT_FILENO);
      dup2(fd[i * 2 - 1], STDIN_FILENO);
      for (uint64_t j = 0; j < 2 * (chain->chain_links_count - 1); ++j) {
        close(fd[j]);
      }

      ///////////

      char* argv[chain->chain_links[i].argc + 2];
      argv[0] = chain->chain_links[i].command;
      memcpy(argv + 1, chain->chain_links[i].argv,
             chain->chain_links[i].argc * sizeof(char*));
      argv[chain->chain_links[i].argc + 1] = NULL;

      execvp(chain->chain_links[i].command, argv);
      perror("execvp");
      return;

    }
  }

  for (uint64_t i = 0; i < 2 * (chain->chain_links_count - 1); ++i) {
    close(fd[i]);
  }

  for (uint64_t i = 0; i < chain->chain_links_count; ++i) {
    wait(NULL);
  }

}

int main(int argc, char* argv[]) {
  if (argc != 2) { return 1; }

  char* str = argv[1];
  if (str == NULL) {
    return 0;
  }

  chain_t chain;
  chain.chain_links_count = 0;

  char* group_border = "|";
  char* word_border  = " \t";

  char* state;
  char* group = strtok_r(str, group_border, &state);

  int group_ind = 0;

  while (group != NULL) {
    while (*group == ' ' || *group == '\t') {
      ++group;
    }
    char* end = group + strlen(group) - 1;
    while (end >= group && (*end == ' ' || *end == '\t')) {
      *end = '\0';
      --end;
    }

    chain_link_t chain_link;
    chain_link.argc = 0;

    char* state2;
    char* word = strtok_r(group, word_border, &state2);
    chain_link.command = word;

    while (word != NULL) {
      word = strtok_r(NULL, word_border, &state2);
      chain_link.argv[chain_link.argc] = word;
      ++chain_link.argc;
    }

    chain.chain_links[chain.chain_links_count] = chain_link;
    ++chain.chain_links_count;

    group = strtok_r(NULL, group_border, &state);
    ++group_ind;
  }

  run_chain(&chain);

  return 0;
}
