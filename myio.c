#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>

#define BLOCK_SIZE 4096

void die(const char *msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

int compare_long_long(const void *a, const void *b) {
    long long x = *(const long long *)a;
    long long y = *(const long long *)b;

    if (x < y) {
        return -1;
    }
    if (x > y) {
        return 1;
    }
    return 0;
}

long long time_diff_us(struct timespec start, struct timespec end) {
    long long sec_diff = (long long)(end.tv_sec - start.tv_sec);
    long long nsec_diff = (long long)(end.tv_nsec - start.tv_nsec);

    return sec_diff * 1000000LL + nsec_diff / 1000LL;
}

void create_file(const char *filename, long long file_size_blocks) {
    int fd;
    char buffer[BLOCK_SIZE];
    long long i;

    memset(buffer, 0, BLOCK_SIZE);

    fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (fd < 0) {
        die("open");
    }

    if (fchmod(fd, 0664) < 0) {
        close(fd);
        die("fchmod");
    }

    for (i = 0; i < file_size_blocks; i++) {
        ssize_t total_written = 0;

        while (total_written < BLOCK_SIZE) {
            ssize_t written = write(fd, buffer + total_written, BLOCK_SIZE - total_written);

            if (written < 0) {
                close(fd);
                die("write");
            }

            total_written += written;
        }
    }

    if (fsync(fd) < 0) {
        close(fd);
        die("fsync");
    }

    if (close(fd) < 0) {
        die("close");
    }
}

void random_io(const char *filename, long long io_size, long long samples) {
    int fd;
    struct stat st;
    long long file_size;
    long long max_offset;
    long long possible_blocks;
    char *buffer;
    long long *latencies;
    long long i;

    if (io_size <= 0 || samples <= 0) {
        fprintf(stderr, "io_size and samples must be positive\n");
        exit(EXIT_FAILURE);
    }

    fd = open(filename, O_RDONLY);
    if (fd < 0) {
        die("open");
    }

    if (stat(filename, &st) < 0) {
        close(fd);
        die("stat");
    }

    file_size = (long long)st.st_size;

    if (io_size > file_size) {
        close(fd);
        fprintf(stderr, "io_size cannot be larger than file size\n");
        exit(EXIT_FAILURE);
    }

    max_offset = file_size - io_size;
    possible_blocks = (max_offset / BLOCK_SIZE) + 1;

    if (possible_blocks <= 0) {
        close(fd);
        fprintf(stderr, "file too small\n");
        exit(EXIT_FAILURE);
    }

    buffer = (char *)malloc(io_size);
    if (buffer == NULL) {
        close(fd);
        die("malloc buffer");
    }

    latencies = (long long *)malloc(sizeof(long long) * samples);
    if (latencies == NULL) {
        free(buffer);
        close(fd);
        die("malloc latencies");
    }

    srandom((unsigned int)time(NULL));

    for (i = 0; i < samples; i++) {
        long long selected_block;
        off_t offset;
        struct timespec start;
        struct timespec end;
        ssize_t total_read = 0;

        selected_block = random() % possible_blocks;
        offset = (off_t)(selected_block * BLOCK_SIZE);

        if (clock_gettime(CLOCK_MONOTONIC, &start) < 0) {
            free(latencies);
            free(buffer);
            close(fd);
            die("clock_gettime start");
        }

        if (lseek(fd, offset, SEEK_SET) < 0) {
            free(latencies);
            free(buffer);
            close(fd);
            die("lseek");
        }

        while (total_read < io_size) {
            ssize_t bytes_read = read(fd, buffer + total_read, io_size - total_read);

            if (bytes_read < 0) {
                free(latencies);
                free(buffer);
                close(fd);
                die("read");
            }

            if (bytes_read == 0) {
                free(latencies);
                free(buffer);
                close(fd);
                fprintf(stderr, "unexpected end of file\n");
                exit(EXIT_FAILURE);
            }

            total_read += bytes_read;
        }

        if (clock_gettime(CLOCK_MONOTONIC, &end) < 0) {
            free(latencies);
            free(buffer);
            close(fd);
            die("clock_gettime end");
        }

        latencies[i] = time_diff_us(start, end);
    }

    qsort(latencies, samples, sizeof(long long), compare_long_long);

    if (samples % 2 == 1) {
        printf("%0.2f\n", (double)latencies[samples / 2]);
    } else {
        double median = ((double)latencies[(samples / 2) - 1] + (double)latencies[samples / 2]) / 2.0;
        printf("%0.2f\n", median);
    }

    free(latencies);
    free(buffer);

    if (close(fd) < 0) {
        die("close");
    }
}

int main(int argc, char *argv[]) {
    int mode;

    if (argc < 2) {
        fprintf(stderr, "Usage: %s 1 filename file_size\n", argv[0]);
        fprintf(stderr, "Usage: %s 2 filename io_size samples\n", argv[0]);
        return EXIT_FAILURE;
    }

    mode = atoi(argv[1]);

    if (mode == 1) {
        long long file_size_blocks;

        if (argc != 4) {
            fprintf(stderr, "Usage: %s 1 filename file_size\n", argv[0]);
            return EXIT_FAILURE;
        }

        file_size_blocks = atoll(argv[3]);
        if (file_size_blocks < 0) {
            fprintf(stderr, "file_size must be >= 0\n");
            return EXIT_FAILURE;
        }

        create_file(argv[2], file_size_blocks);
    } else if (mode == 2) {
        long long io_size;
        long long samples;

        if (argc != 5) {
            fprintf(stderr, "Usage: %s 2 filename io_size samples\n", argv[0]);
            return EXIT_FAILURE;
        }

        io_size = atoll(argv[3]);
        samples = atoll(argv[4]);

        random_io(argv[2], io_size, samples);
    } else {
        fprintf(stderr, "Invalid mode. Use 1 or 2.\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}