#include "storage.h"

#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdbool.h>

typedef struct data {
    char* bytes;
} data_t;

int key_from_path(const char* key, char* path, size_t path_sz) {
  if (key == NULL || path == NULL || path_sz == 0) {
    return -1;
  }
  size_t key_len = strlen(key);
  size_t extra = (key_len % SUBDIR_NAME_SIZE == 0) ? 2 : 0;

  size_t i = 0;
  size_t written = 0;
  path[0] = '\0';

  while (i + SUBDIR_NAME_SIZE < key_len) {
    if (written + SUBDIR_NAME_SIZE + 1 >= path_sz) return -1;
    memcpy(path + written, key + i, SUBDIR_NAME_SIZE);
    written += SUBDIR_NAME_SIZE;
    path[written++] = '/';
    i += SUBDIR_NAME_SIZE;
  }

  size_t tail = key_len - i;
  if (written + tail + 1 + extra > path_sz) return -1;
  memcpy(path + written, key + i, tail);
  written += tail;

  if (extra) {
    path[written++] = '/';
    path[written++] = '@';
  }

  path[written] = '\0';
  return 0;
}

void create_dir(char* dir_path, int rule,
                bool is_create_parents, bool is_fisrt_dir) {
  if (strrchr(dir_path, '/') == NULL) { return; }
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


void del_file(const char* file_path, bool is_rec) {
  struct stat st;
  lstat(file_path, &st);
  if (S_ISDIR(st.st_mode) && !is_rec) { _exit(1); }

  if (!S_ISDIR(st.st_mode)) {
    int is_ok = unlink(file_path);
    if (is_ok == -1) { _exit(1); }
    return;
  }

  DIR* dir = opendir(file_path);
  if (dir == NULL) { _exit(1); }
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
  if (is_rm == -1) { _exit(1); }
}




void storage_init(storage_t* storage, const char* root_path) {
  if (storage == NULL || root_path == NULL) { _exit(1); }

  struct stat st;
  if (stat(root_path, &st) == -1) {
    if (errno == ENOENT) {
      if (mkdir(root_path, 0700) == -1) { _exit(1); }
    } else {
      _exit(1);
    }
  } else if (!S_ISDIR(st.st_mode)) {
    _exit(1);
  }

  char* new_str = malloc(strlen(root_path) + 1);
  memcpy(new_str, root_path, strlen(root_path) + 1);
  if (new_str == NULL) { _exit(1); }

  storage->root_path = new_str;
}

void storage_destroy(storage_t* storage) {
  if (storage == NULL || storage->root_path == NULL) return;
  free(storage->root_path);
  storage->root_path = NULL;
}

version_t storage_get_by_version(storage_t* storage, storage_key_t key,
                                 version_t version, returned_value_t returned_value) {
  size_t key_len = strlen(key);
  size_t extra_syms = (key_len % SUBDIR_NAME_SIZE == 0) ? 2 : 0;
  size_t path_len = key_len + (key_len / SUBDIR_NAME_SIZE) + extra_syms + 1;
  char path[PATH_MAX];

  char rel[path_len];
  if (key_from_path(key, rel, path_len) != 0) {
    return (version_t)-1;
  }

  snprintf(path, sizeof path, "%s/%s", storage->root_path, rel);

  struct stat stat_data;
  int err = stat(path, &stat_data);
  if (err == -1) { return EMPTY_FILE; }

  int fd = open(path, O_RDONLY);
  if (fd == -1) { return (version_t)-1; }

  uint64_t cnt = 0;
  ssize_t cb = pread(fd, &cnt, sizeof cnt, 0);
  if (cb != sizeof cnt) { close(fd); return (version_t)-1; }

  if (version == LATEST_VER) {
    if (cnt == 0) { close(fd); return EMPTY_FILE; }
    version = cnt;
  } else {
    if (version == 0 || version > cnt) { close(fd); return (version_t)-1; }
  }

  off_t off = (off_t)sizeof(uint64_t) + (off_t)(version - 1) * (off_t)MAX_VALUE_SIZE;
  char buffer[MAX_VALUE_SIZE];
  ssize_t rb = pread(fd, buffer, MAX_VALUE_SIZE, off);
  if (rb != MAX_VALUE_SIZE) { close(fd); return (version_t)-1; }

  buffer[MAX_VALUE_SIZE - 1] = '\0';
  size_t n = strnlen(buffer, MAX_VALUE_SIZE);
  memcpy(returned_value, buffer, n + 1);

  close(fd);
  return version;

}

version_t storage_get(storage_t* storage, storage_key_t key, returned_value_t returned_value) {
  return storage_get_by_version(storage, key, LATEST_VER, returned_value);
}


version_t storage_set(storage_t* storage, storage_key_t key, storage_value_t value) {
  char vl[MAX_VALUE_SIZE + 1];
  version_t version = storage_get(storage, key, vl);
  if (version == (version_t)-1) {
    return (version_t)-1;
  }

  size_t key_len = strlen(key);
  size_t extra_syms = (key_len % SUBDIR_NAME_SIZE == 0) ? 2 : 0;
  size_t path_len = key_len + (key_len / SUBDIR_NAME_SIZE) + extra_syms + 1;
  char path[PATH_MAX];

  char rel[path_len];
  if (key_from_path(key, rel, path_len) != 0) {
    return (version_t)-1;
  }

  snprintf(path, sizeof path, "%s/%s", storage->root_path, rel);

  data_t data;
  uint64_t data_sz;
  if (version == EMPTY_FILE) {
    char dirbuff[PATH_MAX];
    strncpy(dirbuff, path, sizeof dirbuff);
    dirbuff[sizeof dirbuff - 1] = '\0';

    char *slash = strrchr(dirbuff, '/');
    if (!slash) return (version_t)-1;
    *slash = '\0';
    create_dir(dirbuff, 0777, true, true);
    *slash = '/';

    data_sz = sizeof(uint64_t) + MAX_VALUE_SIZE;
    data.bytes = calloc(1, data_sz);
    if (!data.bytes) return (version_t)-1;

    uint64_t zero = 0;
    memcpy(data.bytes, &zero, sizeof zero);
    strncpy(data.bytes + sizeof(uint64_t), value, MAX_VALUE_SIZE - 1);
  } else {
    data_sz = MAX_VALUE_SIZE;
    data.bytes = calloc(1, data_sz);
    if (!data.bytes) return (version_t)-1;

    strncpy(data.bytes, value, MAX_VALUE_SIZE - 1);
  }


  int fd = open(path, O_RDWR | O_CREAT, 0666);
  if (fd == -1) { free(data.bytes); return (version_t)-1; }

  uint64_t cnt = 0;
  ssize_t ret = pread(fd, &cnt, sizeof cnt, 0);
  if (ret != sizeof cnt) {
    cnt = 0;
  }

  if (lseek(fd, 0, SEEK_END) == -1) {
    free(data.bytes);
    close(fd);
    return (version_t)-1;
  }

  ssize_t written = write(fd, data.bytes, data_sz);
  if (written != (ssize_t)data_sz) { free(data.bytes); close(fd); return (version_t)-1; }

  cnt++;
  if (pwrite(fd, &cnt, sizeof cnt, 0) != sizeof cnt) {
    free(data.bytes);
    close(fd);
    return (version_t)-1;
  }

  free(data.bytes);
  close(fd);

  return (version == EMPTY_FILE ? 1 : (version + 1));
}
