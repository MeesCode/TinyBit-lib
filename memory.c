
#include <stdint.h>
#include <string.h>
#include "memory.h"
#include "tinybit.h"

struct TinyBitMemory* tinybit_memory;

// Initialize TinyBit memory by clearing all sections
void memory_init() {
    memset(tinybit_memory, 0, TB_MEM_SIZE);
}

// Copy memory from source to destination within TinyBit memory space
void mem_copy(int dst, int src, int size) {
    const int mem_size = (int)TB_MEM_SIZE;
    if (dst < 0 || src < 0 || size < 0) {
        return;
    }
    if (dst > mem_size || size > mem_size - dst) {
        return;
    }
    if (src > mem_size || size > mem_size - src) {
        return;
    }
    memmove(&tinybit_memory[dst], &tinybit_memory[src], size);
}

// Read a byte from TinyBit memory at specified address
uint8_t mem_peek(int dst) {
    const int mem_size = (int)TB_MEM_SIZE;
    if (dst < 0 || dst >= mem_size) {
        return 0;
    }
    return *(uint8_t*)&tinybit_memory[dst];
}

// Write a byte to TinyBit memory at specified address
void mem_poke(int dst, int val) {
    const int mem_size = (int)TB_MEM_SIZE;
    if (dst < 0 || dst >= mem_size) {
        return;
    }
    *(uint8_t*)&tinybit_memory[dst] = val & 0xff;
}