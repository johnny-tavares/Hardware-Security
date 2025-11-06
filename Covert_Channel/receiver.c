#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <inttypes.h>
#include "mem_utils.h"

// Synchronization helper
void synchelp(uint64_t mask) {
    uint64_t timestamp = rdtscp64();
    while (1) {
        if ((timestamp % mask) < 256) {
            break;
        }
        timestamp = rdtscp64();
    }
}

// Shift in new bit into an N-bit buffer
static inline int shift_in(int buffer, int bit, int n) {
    buffer = ((buffer << 1) & ((1 << n) - 1)) | (bit & 1);
    return buffer;
}

int main() {
    int fd = open("/u/yguo51/276_fall25/shared_file", O_RDONLY);
    char *p = mmap(NULL, 77, PROT_READ, MAP_SHARED, fd, 0);

    printf("Press enter to start listening for messages...\n");
    int c = getchar();
    if (c != '\n') return 0;

    // 3-bit preamble: 101
    int preamble = 0b101;
    int preamble_len = 3;

    asm volatile("mfence" ::: "memory");
    synchelp(4 * 4600000000ULL);
    maccess(p);

    uint64_t start = rdtscp();
    while ((rdtscp() - start) < 10000);
    synchelp(30000);

    int preamble_buf = 0;
    int in_preamble = 1;
    int bit_count = 0;
    int value = 0;

    while (1) {
        asm volatile("mfence" ::: "memory");
        int time = memaccesstime(p);
        asm volatile("mfence" ::: "memory");

        int bit = (time < 100) ? 1 : 0;

        if (in_preamble) {
            preamble_buf = shift_in(preamble_buf, bit, preamble_len);
            if (preamble_buf == preamble) {
                // Found preamble
                in_preamble = 0;
                bit_count = 0;
                value = 0;
                // printf("Preamble detected!\n");
            }
        } else {
            // Collect 7 bits for character
            value = (value << 1) | bit;
            bit_count++;

            if (bit_count == 7) {
                printf("%c", value);
                fflush(stdout);

                if (value == '\n') {
                    printf("\n");
                    break;
                }
                // Reset to wait for next preamble
                in_preamble = 1;
                preamble_buf = 0;
            }
        }

        synchelp(30000);
    }

    close(fd);
    return 0;
}
