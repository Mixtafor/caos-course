#include "bloom_filter.h"
#include <stdlib.h>
#include <math.h>

uint64_t my_pow(uint64_t base, uint64_t modulus, uint64_t degree) {
  uint64_t res = 1;
  for (uint64_t i = 0; i < degree; ++i) {
    res = (res * base) % modulus;
  }
  return res;
}

uint64_t calc_hash(const char* str, uint64_t modulus, uint64_t seed) {
  uint64_t hash = 0;
  uint64_t base = 17;

  for (uint64_t i = 0; str[i] != '\0'; ++i) {
    hash += (((uint64_t)str[i] + 1) * (my_pow(base, modulus, i))) % modulus;
    hash %= modulus;
  }

  uint64_t kst = 0x9e3779b97f4a7c15ULL;
  hash ^= seed + kst + (hash << 6) + (hash >> 2);
  return hash % modulus;
}

void bloom_init(struct BloomFilter* bloom_filter, uint64_t set_size, hash_fn_t hash_fn, uint64_t hash_fn_count) {
  bloom_filter->set_size = set_size;
  bloom_filter->hash_fn = hash_fn;
  bloom_filter->hash_fn_count = hash_fn_count;
  bloom_filter->set = calloc(ceil(set_size / 64), sizeof(uint64_t));
}

void bloom_destroy(struct BloomFilter* bloom_filter) {
  free(bloom_filter->set);
  bloom_filter->set = NULL;
}

void bloom_insert(struct BloomFilter* bloom_filter, Key key) {
  uint64_t hash = calc_hash(key, bloom_filter->set_size, bloom_filter->hash_fn_count);
  bloom_filter->set[hash / 64] |= 1ull << (hash % 64);
}

bool bloom_check(struct BloomFilter* bloom_filter, Key key) {
  uint64_t hash = calc_hash(key, bloom_filter->set_size, bloom_filter->hash_fn_count);
  return (bloom_filter->set[hash / 64]) & (1ull << (hash % 64));
}
