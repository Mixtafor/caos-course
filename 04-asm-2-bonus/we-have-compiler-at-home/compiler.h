#ifndef COMPILER_H
#define COMPILER_H

typedef struct {
    char name[256];
    void *addr;
} symbol_t;


int compile(const char *expression, const symbol_t **symbol_table, void *opcodes_out);

#endif  // COMPILER_H
