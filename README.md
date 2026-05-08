# C Random I/O Benchmark

Small C benchmark for creating block-aligned test files and measuring median random-read latency.

## Build

```bash
make
```

## Usage

Create a test file made of 4 KB blocks:

```bash
./myio 1 testfile.bin 1024
```

Run random reads and print median latency in microseconds:

```bash
./myio 2 testfile.bin 4096 1000
```

Arguments:

- Mode `1`: `filename file_size_blocks`
- Mode `2`: `filename io_size_bytes samples`

## Clean

```bash
make clean
```
