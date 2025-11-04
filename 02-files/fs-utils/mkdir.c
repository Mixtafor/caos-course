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



void create_dir(char* dir_path, int rule,
                bool is_create_parents, bool is_fisrt_dir) {
  if (strcmp(dir_path, "") == 0) { return; }
  char* last_dir = strrchr(dir_path, '/');
  if (last_dir == NULL) { _exit(1); }
  *last_dir = '\0';
  create_dir(dir_path, rule, is_create_parents, false);
  *last_dir = '/';

  int err = mkdir(dir_path, rule);
  if (err == 0) {
    if (!is_fisrt_dir && !is_create_parents) {
      rmdir(dir_path);
      _exit(1);
    }
  } else if (errno != EEXIST) {
    _exit(1);
  }
}


int main(int argc, char* argv[]) {

  struct option option_obj[] = {
          {"mode", required_argument, NULL, 'm'},
  };
  int option_index = 0;
  int opt;
  int rule = 0777;

  bool is_create_parents = false;
  char* endptr;

  while ((opt = getopt_long(argc, argv, "pm:", option_obj, &option_index)) != -1) {
    switch (opt) {
      case 'm':
        rule = strtol(optarg, &endptr, 8);
        break;
      case 'p':
        is_create_parents = true;
        break;
      case '?':
        _exit(1);
    }
  }

  for (int i = optind; i < argc; ++i) {
    create_dir(argv[i], rule, is_create_parents, true);
  }

  return 0;
}