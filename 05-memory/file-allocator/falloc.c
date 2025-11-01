#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdbool.h>
#include <errno.h>
#include <stdlib.h>

#include "falloc.h"

int find_first_zero_bit(const uint64_t* mask, size_t allowed_page_count) {
  for (size_t i = 0; i < allowed_page_count; ++i) {
    size_t w = i >> 6;
    size_t b = i % 64;
    if (((mask[w] >> b) & 1ull) == 0ull) {
      return (int)i;
    }
  }
  return -1;
}

void set_bit_to_zero(uint64_t* mask, size_t bit_num) {
  mask[bit_num / 64] &= ~(UINT64_C(1) << (bit_num % 64));
}

void set_bit_to_one(uint64_t* mask, size_t bit_num) {
  mask[bit_num / 64] |=(UINT64_C(1) << (bit_num % 64));
}

uint64_t count_set_bits(const uint64_t* mask, uint64_t allowed_page_count) {
  uint64_t count = 0;
  for (uint64_t i = 0; i < allowed_page_count; ++i) {
    size_t w = i >> 6;
    size_t b = i % 64;
    if ((mask[w] >> b) & 1ull) {
      count++;
    }
  }
  return count;
}


void falloc_init(file_allocator_t* allocator, const char* filepath, uint64_t allowed_page_count) {
  allocator->base_addr = NULL;
  struct stat st;
  int err_code = stat(filepath, &st);
  bool is_file_exists = (err_code != -1);

  if (!is_file_exists && errno != ENOENT) {
    exit(1);
  }

  int fd;
  fd = open(filepath, O_CREAT | O_RDWR, 0777);
  if (fd == -1) { exit(1); }

  size_t words = (allowed_page_count + 63) / 64;
  size_t mask_bytes = words * sizeof(uint64_t);
  uint64_t total_size = allowed_page_count * PAGE_SIZE + mask_bytes;

//  if (!is_file_exists) {
//    int is_ok = ftruncate(fd, allowed_page_count * PAGE_SIZE);
//    if (is_ok == -1) {
//      close(fd);
//      exit(1);
//    }
//  } else if (st.st_size != allowed_page_count * PAGE_SIZE) {
//    close(fd);
//    exit(1);
//  }
  int is_ok = ftruncate(fd, total_size);
  if (is_ok == -1) {
    close(fd);
    exit(1);
  }

  void* mem = mmap(NULL, allowed_page_count * PAGE_SIZE, PROT_READ | PROT_WRITE,
                   MAP_SHARED, fd, 0);

  if (mem == MAP_FAILED) {
    close(fd);
    exit(1);
  }

//  char path[] = "/tmp/pagemaskXXXXXX";
//  int tmp_fd = mkstemp(path);
//  if (tmp_fd == -1) {
//    close(fd);
//    exit(1);
//  }
//
//  if (ftruncate(tmp_fd, words * sizeof(uint64_t)) == -1) {
//    close(tmp_fd);
//    close(fd);
//    exit(1);
//  }
  allocator->page_mask = mmap(NULL, mask_bytes, PROT_READ | PROT_WRITE,
                              MAP_SHARED, fd, allowed_page_count * PAGE_SIZE);
  if (allocator->page_mask == MAP_FAILED) {
    close(fd);
    exit(1);
  }

  allocator->fd = fd;
  allocator->base_addr = mem;
//  allocator->curr_page_count = 0;
//
//  for (size_t i = 0; i < words; ++i) {
//    allocator->page_mask[i] = 0;
//  }

  if (!is_file_exists) {
    for (size_t i = 0; i < words; ++i) {
      allocator->page_mask[i] = 0;
    }
    allocator->curr_page_count = 0;
  } else {
    allocator->curr_page_count = count_set_bits(allocator->page_mask, allowed_page_count);
  }

  allocator->allowed_page_count = allowed_page_count;
}

void falloc_destroy(file_allocator_t* allocator) {
  msync(allocator->base_addr, allocator->allowed_page_count * PAGE_SIZE, MS_SYNC);
  msync(allocator->page_mask, ((allocator->allowed_page_count + 63) / 64) * sizeof(uint64_t), MS_SYNC);

  munmap(allocator->base_addr, allocator->allowed_page_count * PAGE_SIZE);
  munmap(allocator->page_mask, ((allocator->allowed_page_count + 63) / 64) * sizeof(uint64_t));
  allocator->base_addr = NULL;
  allocator->page_mask = NULL;
  close(allocator->fd);
}

void* falloc_acquire_page(file_allocator_t* allocator) {
  if (allocator->curr_page_count >= allocator->allowed_page_count) {
    return NULL;
  }
  int bit_num = find_first_zero_bit(allocator->page_mask, allocator->allowed_page_count);
  if (bit_num < 0 || (uint64_t)bit_num >= allocator->allowed_page_count) { return NULL; }
  set_bit_to_one(allocator->page_mask, bit_num);
  ++allocator->curr_page_count;
  return allocator->base_addr + PAGE_SIZE * bit_num;
}

void falloc_release_page(file_allocator_t* allocator, void** addr) {
  int bit_num = (*addr - allocator->base_addr) / PAGE_SIZE;
  if (bit_num >= 0 && bit_num < (int)allocator->allowed_page_count) {
    set_bit_to_zero(allocator->page_mask, bit_num);
    --allocator->curr_page_count;
  }
  *addr = NULL;
}
