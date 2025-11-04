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

struct ListNode* read_linked_list(const char *filepath) {
  int fd = open(filepath, O_RDONLY);
  if (fd == -1) {
    perror("open");
    _exit(1);
  }

  struct ListNode* head = NULL;
  struct ListNode* cur = head;
  struct ListNode* prev = NULL;

  char country_code[2];
  int32_t part_number;

  off_t offset_st = lseek(fd, 0, SEEK_SET);
  //off_t offset = offset_st;

  int32_t start_num = 0;

  int err_ret = read(fd, &start_num, 4);
  if (err_ret != 4)  {close(fd); _exit(1); }
  //offset += 4;

  while (true) {
    err_ret = read(fd, country_code, 2);
    if (err_ret != 2) {close(fd); _exit(1); }
    //offset += 2;

    err_ret = read(fd, &part_number, 4);
    if (err_ret != 4) {close(fd); _exit(1); }
    //offset += 4;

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
    //offset = offset_st + start_num;
    lseek(fd, start_num, SEEK_SET);
    err_ret = read(fd, &start_num, 4);
    if (err_ret != 4) {close(fd); _exit(1); }
    //offset += 4;
  }

  close(fd);
  return head;
}
