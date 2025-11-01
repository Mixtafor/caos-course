#include <pcre.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>

char* substr(const char* src, int start, int length) {
  int src_len = strlen(src);

  if (start < 0 || start >= src_len) { return NULL; }

  if (start + length > src_len)
    length = src_len - start;

  char* sub = malloc(length + 1);
  if (!sub) { return NULL; }

  memcpy(sub, src + start, length);
  sub[length] = '\0';
  return sub;
}


int write_in_stdout(const char* str) {
  ssize_t cnt = write(STDOUT_FILENO, str, strlen(str));
  if (cnt < 0) { return 1; }
  write(STDOUT_FILENO, "\n", 1);
  return 0;
}

int read_str(const char* str, pcre* re, const char* file_path) {
  int match_vector[2];
  int read_cnt = 0;
  int start_offset = 0;
  int line_number = 1;

  for (int i = 0; i < strlen(str); ++i) {
    if (str[i] == '\n') {
      read_cnt = pcre_exec(re, NULL, str, i,
                           start_offset, 0, match_vector, 2);

      if (read_cnt > 0) {
        int len_num = snprintf(NULL, 0, "%d", line_number);
        char output[strlen(file_path) + (i - start_offset) + len_num + 3 + 1];
        char* substring = substr(str, start_offset, i - start_offset);
        snprintf(output, strlen(file_path) + (i - start_offset) + len_num + 3 + 1,
                 "%s:%d: %s", file_path, line_number, substring);
        free(substring);
        int is_ok = write_in_stdout(output);
        if (is_ok > 0) { return 1; }
      }

      start_offset = i + 1;
      line_number++;
    }
  }

  int i = strlen(str);
  read_cnt = pcre_exec(re, NULL, str, i,
                       start_offset, 0, match_vector, 2);

  if (read_cnt > 0) {
    int len_num = snprintf(NULL, 0, "%d", line_number);
    char output[strlen(file_path) + (i - start_offset) + len_num + 3 + 1];
    char* substring = substr(str, start_offset, i - start_offset);
    snprintf(output, strlen(file_path) + (i - start_offset) + len_num + 3 + 1,
             "%s:%d: %s", file_path, line_number, substring);
    free(substring);
    int is_ok = write_in_stdout(output);
    if (is_ok > 0) { return 1; }
  }

  return 0;
}


void write_files_in_dir(const char* file_path, pcre* re) {
  struct stat st;
  lstat(file_path, &st);

  if (!S_ISDIR(st.st_mode)) {
    int fd = open(file_path, O_RDONLY);
    if (fd == -1) { _exit(1); }
    char* file_data = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    int is_ok = read_str(file_data, re, file_path);

    munmap(file_data, st.st_size);
    close(fd);
    if (is_ok == 1) { _exit(1); }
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
    write_files_in_dir(new_file_path, re);
    free(new_file_path);
  }
  closedir(dir);
}



int main(int argc, char* argv[]) {
  if (argc != 3) {
    return 1;
  }
  const char* regex = argv[1];
  const char* dir = argv[2];

  const char* error;
  int err_offset;

  pcre* re = pcre_compile(regex, 0, &error, &err_offset, NULL);
  if (re == NULL) {
    fprintf(stderr, "%s", error);
    return 1;
  }

  write_files_in_dir(dir, re);

  pcre_free(re);
  return 0;
}
