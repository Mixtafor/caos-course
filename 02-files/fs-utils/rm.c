#include <getopt.h>
#include <dirent.h>
#include <stdbool.h>
#include <sys/fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

void throw_err(int fd) {
  close(fd);
  _exit(1);
}

void del_file(const char* file_path, bool is_rec) {
  int fd = open(file_path, O_RDONLY);
  if (fd == -1) {
    //if (errno == ENOENT) { return; }
    _exit(1);
  }
  struct stat st;
  fstat(fd, &st);
  if (S_ISDIR(st.st_mode) && !is_rec) { throw_err(fd); }

  if (!S_ISDIR(st.st_mode)) {
    int is_ok = unlink(file_path);
    if (is_ok == -1) { throw_err(fd); }
    close(fd);
    return;
  }

  DIR* dir = opendir(file_path);
  if (dir == NULL) { throw_err(fd); }
  struct dirent* entry;
  while ((entry = readdir(dir)) != NULL) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) { continue; }

    char* new_file_path = calloc(1, strlen(file_path) + 1 + strlen(entry->d_name) + 1);
    snprintf(new_file_path, strlen(file_path) + 1 + strlen(entry->d_name) + 1,
             "%s/%s", file_path, entry->d_name);
    del_file(new_file_path, is_rec);
    free(new_file_path);
  }
  closedir(dir);
  int is_rm = rmdir(file_path);
  if (is_rm == -1) { throw_err(fd); }

  close(fd);
}


int main(int argc, char* argv[]) {
  int opt;
  bool is_rec = false;
  while (opt = getopt(argc, argv, "r"), opt != -1) {
    switch (opt) {
      case 'r':
        is_rec = true;
        break;
      case '?':
        _exit(1);
    }
  }

  for (int i = optind; i < argc; ++i) {
    del_file(argv[i], is_rec);
  }

    return 0;
}