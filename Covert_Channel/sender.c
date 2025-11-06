#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <inttypes.h>
#include "mem_utils.h"

// Synchronization helper: spin until (timestamp % mask) < 256
void synchelp(uint64_t mask) {
    uint64_t timestamp = rdtscp64();
    while (1) {
        if ((timestamp % mask) < 256) {
            break;
        }
        timestamp = rdtscp64();
    }
}

int main() {
    char* line = NULL;
    size_t buf = 0;

    int fd = open("/u/yguo51/276_fall25/shared_file", O_RDONLY);
    char *p = mmap(NULL, 77, PROT_READ, MAP_SHARED, fd, 0);

    printf("Please type a message\n");
    int len = getline(&line, &buf, stdin);

    // Encode message into 7-bit ASCII
    int** arr = malloc(len * sizeof(int*));
    for (int i = 0; i < len; i++) {
        arr[i] = malloc(7 * sizeof(int));
    }
    for (int i = 0; i < len; i++) {
        for (int j = 1; j < 8; j++) {
            uint8_t bits = (uint8_t)line[i];
            bits = bits << j;
            bits = bits >> 7;
            arr[i][j-1] = bits ? 1 : 0;
        }
    }

    // Define a 3-bit preamble
    int preamble[3] = {1,0,1};

    int totalbits = len * 7; // only count actual information bits
    uint64_t timestamp1, timestamp2;

    asm volatile("mfence" ::: "memory");
    synchelp(4 * 4600000000ULL);
    timestamp1 = rdtscp64();

    // Main transmission loop
    for (int i = 0; i < len; i++) {
        // --- Send 3-bit preamble before each character ---
        for (int pbit = 0; pbit < 3; pbit++) {
            uint64_t start = rdtscp();
            while ((rdtscp() - start) < 1500); // shorter busy wait

            if (preamble[pbit]) {
                for (int j = 0; j < 30; j++) {
                    maccess(p);
                }
            } else {
                for (int j = 0; j < 30; j++) {
                    flush(p);
                }
            }
            synchelp(30000);
        }

        // --- Send actual 7 bits of character ---
        for (int k = 0; k < 7; k++) {
            uint64_t start = rdtscp();
            while ((rdtscp() - start) < 1500); // shorter busy wait

            if (arr[i][k]) {
                for (int j = 0; j < 30; j++) {
                    maccess(p);
                }
            } else {
                for (int j = 0; j < 30; j++) {
                    flush(p);
                }
            }
            synchelp(30000);
        }
    }

    timestamp2 = rdtscp64();

    // Throughput measurement (only info bits)
    double cycles_per_sec = 2294776668.0;
    double elapsed = (timestamp2 - timestamp1) / cycles_per_sec;
    double kbps = (totalbits / elapsed) / 1000.0;

    printf("Throughput: %.2f kb/s\n", kbps);

    // Cleanup
    for (int i = 0; i < len; i++) {
        free(arr[i]);
    }
    free(arr);
    free(line);
    close(fd);

    return 0;
}
