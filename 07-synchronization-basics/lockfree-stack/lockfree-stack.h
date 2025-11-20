#pragma once

#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>

typedef struct node_t {
    _Atomic(struct node_t*) prev;
    uintptr_t val;
} node_t;


typedef struct lfstack {
    _Atomic(node_t*) top;
} lfstack_t;


int lfstack_init(lfstack_t* stack) {
  atomic_store(&(stack->top), NULL);
  return 0;
}

int lfstack_push(lfstack_t *stack, uintptr_t value) {
  node_t* new_node = malloc(sizeof(node_t));

  node_t* old_head = atomic_load(&(stack->top));
  new_node->val = value;

  do {
    new_node->prev = old_head;
  } while (!atomic_compare_exchange_weak(&(stack->top), &old_head, new_node));

  return 0;
}

int lfstack_pop(lfstack_t *stack, uintptr_t *value) {
  *value = 0;
  node_t* old_head = atomic_load(&(stack->top));
  node_t* new_head = NULL;
  do {
    if (old_head != NULL) {
      new_head = atomic_load(&(old_head->prev));
      *value = old_head->val;
    }
  } while (!atomic_compare_exchange_weak(&(stack->top), &old_head, new_head));
  free(old_head);

  return 0;
}

int lfstack_destroy(lfstack_t *stack) {
  atomic_store(&(stack->top), NULL);
  return 0;
}


