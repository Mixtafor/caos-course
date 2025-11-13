#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>

#include "lca.h"

const pid_t init_proc = 1;


void make_step(pid_t* pid) {
  char path[64];
  snprintf(path, sizeof(path), "/proc/%d/status", *pid);
  int fd = open(path, O_RDONLY);

  if (fd == -1) {
    return;
  }

//  struct stat st;
//  int is_ok = fstat(fd, &st);
//  if (is_ok == -1) {
//    close(fd);
//    return;
//  }

  char buff[128];

  size_t cnt_bytes = read(fd, buff, 128);
  char* ptr = strstr(buff, "PPid:\t");
  pid_t ppid = 0;
  sscanf(ptr, "%*[^:]:\t %d", &ppid);

  *pid = ppid;

  //free(buff);
  close(fd);
}


ssize_t depth(pid_t pid) {
  ssize_t depth = 0;
  while (pid != init_proc) {
    make_step(&pid);
    ++depth;
  }

  return depth;
}


pid_t find_lca(pid_t x, pid_t y) {
  // TODO: find p = LCA(x, y)
  ssize_t dep_x = depth(x);
  ssize_t dep_y = depth(y);

  while (dep_x != dep_y) {
    if (dep_x > dep_y) {
      make_step(&x);
      --dep_x;
    } else {
      make_step(&y);
      --dep_y;
    }
  }

  while (x != y) {
    make_step(&x);
    make_step(&y);
  }

  return x;
}
