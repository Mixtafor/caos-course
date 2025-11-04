#include <unistd.h>
#include <sys/fcntl.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>

void throw(void* buffer, int fd) {
  free(buffer);
  close(fd);
  _exit(1);
}

int main(int argc, const char* argv[]) {
  if (argc != 2) { _exit(1); }

  const char* file_name = argv[1];
  int fd = open(file_name, O_RDONLY);
  if (fd == -1) { _exit(1); }

  struct stat st1;
  int is_ok = fstat(fd, &st1);
  if (is_ok == -1) { close(fd); _exit(1); }

  void* buffer = malloc(st1.st_blksize);
  if (buffer == NULL) { close(fd); _exit(1); }

  while (true) {
    int cnt = read(fd, buffer, st1.st_blksize);
    if (cnt > 0) {
      int is_ok = write(STDOUT_FILENO, buffer, cnt);
      //printf("%d символов\n", is_ok);
      if (is_ok == -1) { throw(buffer, fd); }
    }
    if (cnt < 0) { throw(buffer, fd); }
  }

  free(buffer);
  close(fd);
  return 0;
}

