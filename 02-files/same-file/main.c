#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>

int is_same_file(const char* lhs_path, const char* rhs_path) {
  if (lhs_path == NULL || rhs_path == NULL) { return -1; }

  struct stat buf1;
  int code1 = stat(lhs_path, &buf1);
  int errno1 = errno;

  struct stat buf2;
  int code2 = stat(rhs_path, &buf2);
  int errno2 = errno;

  if (code1 == -1 || code2 == -1) {
    if (errno1 == ENOENT || errno1 == ENOTDIR || errno1 == ELOOP ||
        errno2 == ENOENT || errno2 == ENOTDIR || errno2 == ELOOP) {
      return false;
    }
    return -1;
  }
  return (buf1.st_ino == buf2.st_ino) && (buf1.st_dev == buf2.st_dev);
}

int main(int argc, const char* argv[]) {
  if (argc != 3) { return -1; }
  const char* lhs_path = argv[1];
  const char* rhs_path = argv[2];
  int ret = is_same_file(lhs_path, rhs_path);
  if (ret == -1) { return -1; }
  if (ret) {
    printf("yes\n");
  } else {
    printf("no\n");
  }

  return 0;
}
