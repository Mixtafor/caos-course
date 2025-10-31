#include "linked_list.h"
#include <fcntl.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>

struct ListNode* read_linked_list(const char *filepath) {
  int fd = open(filepath, O_RDONLY);
  if (fd == -1) {
    perror("open");
    _exit(1);
  }

  struct stat statbuf;
  int is_ok = fstat(fd, &statbuf);
  if (is_ok == -1) {
    perror("fstat");
    close(fd);
    _exit(1);
  }

  size_t file_off = 0;
  char* data = mmap(NULL, statbuf.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
  if (data == MAP_FAILED) {
    perror("mmap");
    close(fd);
    _exit(1);
  }

  struct ListNode* head = NULL;
  struct ListNode* cur = head;
  struct ListNode* prev = NULL;

  char country_code[2];
  int32_t part_number;

  int32_t start_num = 0;

//  int err_ret = read(fd, &start_num, 4);
//  if (err_ret != 4)  {close(fd); _exit(1); }
  memcpy(&start_num, data, 4);
  file_off += 4;
  while (true) {
//    err_ret = read(fd, country_code, 2);
//    if (err_ret != 2) {close(fd); _exit(1); }
    memcpy(country_code, data + file_off, 2);
    file_off += 2;

//    err_ret = read(fd, &part_number, 4);
//    if (err_ret != 4) {close(fd); _exit(1); }
    memcpy(&part_number, data + file_off, 4);
    file_off += 4;

    cur = calloc(1, sizeof(struct ListNode));
    if (prev != NULL) {
      prev->next = cur;
    }
    if (head == NULL) {
      head = cur;
    }

    cur->part_number = part_number;
    memcpy(cur->country_code, country_code, 2);
    cur->next = NULL;

    prev = cur;

    if (start_num == -1) {
      break;
    }
    //lseek(fd, start_num, SEEK_SET);
//    err_ret = read(fd, &start_num, 4);
//    if (err_ret != 4) {close(fd); _exit(1); }
    file_off = start_num;
    memcpy(&start_num, data + file_off, 4);
    file_off += 4;
  }

  munmap(data, statbuf.st_size);
  close(fd);
  return head;
}
