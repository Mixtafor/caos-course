#define _GNU_SOURCE

#include <signal.h>
#include <sys/fcntl.h>
#include <unistd.h>
#include <stdlib.h>

int glob_fd;

void error_handler(int signum) {
  int cnt = write(glob_fd, &signum, sizeof(int));
  if (cnt != sizeof(int)) {
    _exit(1);
  }
}

int signalfd() {
  int fds[2];
  int ok = pipe(fds);
  if (ok < 0) {
    _exit(1);
  }
  glob_fd = fds[1];

  for (int sig_num = 1; sig_num < 32; ++sig_num) {
    if ((sig_num != SIGKILL) && (sig_num != SIGSTOP)) {
      signal(sig_num, error_handler);
    }
  }

  return fds[0];
}
