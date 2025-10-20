#include "utf8_file.h"

#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>

inline int read_byte(int fd, unsigned char* out) {
  ssize_t err = read(fd, out, 1);
  if (err == 1) return 1;
  if (err == 0) return 0;
  return -1;
}

inline int write_byte(int fd, unsigned char* inp) {
  ssize_t err = write(fd, inp, 1);
  if (err == 1) return 1;
  if (err == 0) return 0;
  return -1;
}

uint32_t len_to_min_val[7] = {
  0, 0x00000000, 0x00000080, 0x00000800,
  0x00010000, 0x00200000, 0x04000000
};

inline int val_to_len(const uint32_t val) {
  for (int i = 1; i < 6; ++i) {
    if (val < len_to_min_val[i + 1]) { return i; }
  }
  if (val <= 0x7FFFFFFF) { return 6; }
  return -1;
}

static const unsigned char masks[6] = {
        0x80, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE
};

static const unsigned char prefixes[6] = {
        0x00, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC
};

#define CONT_MASK           0xC0
#define CONT_EXPECT         0x80

int utf8_write(utf8_file_t* f, const uint32_t* str, size_t count) {
  int write_syms = 0;
  for (size_t i = 0; i < count; ++i) {
    unsigned char buffer[6] = {0, 0, 0, 0, 0, 0};
    uint32_t code = str[i];
    ////fprintf(stderr, "[WRITE] cp=%u (0x%X)\n", code, code);
    int len = val_to_len(code);
    ////fprintf(stderr, "[WRITE] len=%d\n", len);
    if (len == -1) {
      errno = EILSEQ;
      return -1;
    }

    for (size_t j = 1; j < len; ++j) {
      //unsigned char sym = code & ~CONT_MASK;
      unsigned char sym = (unsigned char)(code & 0x3F);
      sym |= CONT_EXPECT;
      code >>= 6;
      buffer[6 - j] = sym;
    }

    unsigned char first_byte_char = prefixes[len - 1] | code;
    buffer[6 - len] = first_byte_char;

    for (int j = 6 - len; j < 6; ++j) {
      ////fprintf(stderr, "[WRITE] bytes:");
      int err = write_byte(f->fd, &buffer[j]);
      //fprintf(stderr, " %02X", buffer[j]);
      //fprintf(stderr, "\n");
      if (err <= 0) return err;
    }
    ++write_syms;
  }
  return write_syms;
}

int utf8_read(utf8_file_t* f, uint32_t* res, size_t count) {
  int read_syms = 0;
  for (size_t i = 0; i < count; ++i) {
    unsigned char first_byte_char;
    int err = read_byte(f->fd, &first_byte_char);
    //fprintf(stderr, "[READ] b0=%02X, err=%d\n", first_byte_char, err);
    if (err == 0) {
      return (read_syms == 0) ? 0 : read_syms;
    }
    if (err < 0) {
      return -1;
    }

    size_t len = 0;
    uint32_t value = 0;

    for (size_t idx = 0; idx < 6; ++idx) {
      if ((first_byte_char & masks[idx]) == prefixes[idx]) {
        len = idx + 1;
        value = (unsigned char)(first_byte_char & (unsigned char)~masks[idx]);
        break;
      }
    }

    //fprintf(stderr, "[READ] head: len=%zu, init_val=%u (0x%X)\n", len, value, value);

    if (len == 0) {
      //fprintf(stderr, "[READ][ERR] bad head byte %02X -> EILSEQ\n", first_byte_char);

      errno = EILSEQ;
      return -1;
    }
    for (size_t _ = 1; _ < len; ++_) {
      unsigned char next_byte_char;
      if (read_byte(f->fd, &next_byte_char) != 1) {
        errno = EILSEQ;
        return -1;
      }

      //fprintf(stderr, "[READ] cont[%zu]=%02X, acc_val=%u (0x%X)\n",
              //(size_t)_, next_byte_char, value, value);

      if ((next_byte_char & CONT_MASK) != CONT_EXPECT) {
        errno = EILSEQ;
        return -1;
      }
      //value = (value << 6) | (next_byte_char & ~CONT_MASK);
      value = (value << 6) | (next_byte_char & 0x3F);
    }

    res[i] = value;
    ++read_syms;
  }
  return read_syms;
}

utf8_file_t* utf8_fromfd(int fd) {
  utf8_file_t* ptr = calloc(1, sizeof(utf8_file_t));
  if (ptr == NULL) { _exit(1); }
  ptr->fd = fd;
  return ptr;
}
