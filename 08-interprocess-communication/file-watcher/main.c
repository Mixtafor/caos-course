#include <linux/limits.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
//#include <sys/syslimits.h>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
//#include <libc.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/user.h>



typedef struct Counter {
    char filename[PATH_MAX];
    int counter;
    struct Counter* next;
} Counter;

typedef struct Counters {
    struct Counter* head;
} Counters;

void increment(Counters* counters, char* filename, int value) {
  Counter* current = counters->head;
  while (current != NULL) {
    if (strncmp(current->filename, filename, PATH_MAX) == 0) {
      current->counter += value;
      return;
    }
    current = current->next;
  }
  Counter* new_head = malloc(sizeof(Counter));
  new_head->next = counters->head;
  new_head->counter = value;
  snprintf(new_head->filename, PATH_MAX, "%s", filename);
  counters->head = new_head;
}

void print(Counters* counters) {
  Counter* current = counters->head;
  while (current != NULL) {
    printf("%s:%d\n", current->filename, current->counter);
    current = current->next;
  }
}

void traced(int argc, char *argv[]) {
  ptrace(PTRACE_TRACEME, 0, NULL, NULL);
  kill(getpid(), SIGSTOP);

  execvp(argv[1], argv + 1);
}

void tracer(int chld_pid, Counters* counters) {
  int stat;
  waitpid(chld_pid, &stat, 0);
  ptrace(PTRACE_SETOPTIONS, chld_pid, 0, PTRACE_O_TRACESYSGOOD);

  while (WIFSTOPPED(stat) && !WIFEXITED(stat)) {
    struct user_regs_struct reg_struct;
    ptrace(PTRACE_SYSCALL, chld_pid, 0, 0);
    waitpid(chld_pid, &stat, 0);
    if (WIFEXITED(stat)) { break; }
    if (!(WIFSTOPPED(stat) && (WSTOPSIG(stat) & 0x80))) { continue; }

    ptrace(PTRACE_GETREGS, chld_pid, NULL, &reg_struct);
    int syscall_num = reg_struct.orig_rax;
    int fd;
    if (syscall_num == 1) {
      fd = reg_struct.rdi;
    }

    ptrace(PTRACE_SYSCALL, chld_pid, 0, 0);
    waitpid(chld_pid, &stat, 0);
    if (WIFEXITED(stat)) { break; }
    ptrace(PTRACE_GETREGS, chld_pid, NULL, &reg_struct);

    int cnt_bytes_written = reg_struct.rax;

    if (syscall_num == 1) {
      char link_path[PATH_MAX];
      char target_path[PATH_MAX];

      snprintf(link_path, PATH_MAX, "/proc/%d/fd/%d", chld_pid, fd);

      size_t len = readlink(link_path, target_path, sizeof(target_path) - 1);

      if (len != -1) {
        target_path[len] = '\0';
      } else { continue; }

      if (target_path[0] != '/') {
        continue;
      }

      increment(counters, target_path, cnt_bytes_written);
    }
  }

}

int main(int argc, char *argv[]) {
  if (argc < 2) { return 1; }

  Counters* counters = malloc(sizeof(Counter));
  counters->head = NULL;

  pid_t chld_pid = fork();
  if (chld_pid == 0) {
    traced(argc, argv);
  } else {
    tracer(chld_pid, counters);
  }

  print(counters);
}
