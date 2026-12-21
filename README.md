# Linux eBPF Bloom Filter Experiments

How does the false positive rate change when a Linux Bloom filter map holds **15,000 integers** against a sizing target of **10,000 entries**?

I wrote two C programs that use libbpf to create and query kernel maps from user space. The main experiment varies the hash count from 1 to 15. The largest drops in false positives coincide with increases in the kernel's bitmap allocation.

[Full experiment log (Traditional Chinese)](https://hackmd.io/@sysprog/SkOZ6mN4eg) · [Experiment source](test_bloom_user1.c) · [Minimal example](test_bloom_user_min.c)

## How the experiment works

A Bloom filter can rule out membership. A positive lookup means the value *may* be present. Testing values known to be absent makes every positive result a measurable false positive.

```mermaid
flowchart LR
    A["C test harness"] --> B["libbpf"]
    B --> C["Create a fresh kernel map for each k"]
    C --> D["Insert 15,000 integers"]
    D --> E["Probe 100,000 absent integers"]
    E --> F["Report false positive rate"]
```

| Step | Implementation in [test_bloom_user1.c](test_bloom_user1.c) |
| --- | --- |
| Create | `create_bloom` sets `map_extra` to the hash count and creates a `BPF_MAP_TYPE_BLOOM_FILTER` map with zero key size and integer values. |
| Populate | `insert_elements` inserts integers 0 through 14,999 with `bpf_map_update_elem`. |
| Probe | `measure_fpr` checks 138,456 through 238,455. These values never overlap the inserted range. |
| Count | A return value of 0 counts as a false positive. The expected miss is `-ENOENT`. Other errors stop the run. |

The program prints **100 × positive lookups / 100,000** for each configuration and closes the map before the next iteration.

## Results

The [project report](https://hackmd.io/@sysprog/SkOZ6mN4eg) records ten runs for each of 15 configurations. The table below shows selected means recalculated from the ten displayed measurements per row, rounded to four decimal places. These replace inconsistent averages in the report for k = 5 and 10.

| Hash count (k) | Derived bitmap size | Mean false positive rate |
| ---: | ---: | ---: |
| 4 | 8 KiB | 12.9552% |
| 5 | 16 KiB | 1.5886% |
| 9 | 16 KiB | 1.8763% |
| 10 | 32 KiB | 0.0266% |

**Why the jumps?** The program's startup message says “Fixed m”, but only `max_entries` stays fixed. For these inputs, the [Linux allocation code](https://github.com/torvalds/linux/blob/v6.12/kernel/bpf/bloom_filter.c) scales the bit count by roughly 1.4 × max_entries × k and rounds up to a power of two. At k = 4, 56,000 bits round up to 65,536. At k = 5, 70,000 bits round up to 131,072.

The bitmap doubles at both transitions shown above. Within the same 16 KiB allocation, k = 9 produced more false positives than k = 5. This sweep measures the combined effect of hash count and memory allocation. It cannot establish an optimal hash count for a fixed memory budget.

## Build and run

Use a Linux host with Bloom filter map support, permission to create BPF maps, a C compiler, and development packages for libbpf, libelf and zlib. With system libbpf and pkg-config installed, run these commands from the repository root.

```sh
cc -O2 -Wall -include string.h test_bloom_user1.c -o test_bloom_user1 $(pkg-config --cflags --libs libbpf)
cc -O2 -Wall -include string.h test_bloom_user_min.c -o test_bloom_user_min $(pkg-config --cflags --libs libbpf)
./test_bloom_user1
```

The commands explicitly include `string.h` for `strerror`. The repository [makefile](makefile) uses a separate local static library layout and expects `libbpf/libbpf.a`.

After two header lines, the sweep prints 15 percentages in order from k = 1 to 15. To capture ten independent executions, use an empty output directory.

```sh
mkdir bloom-runs && for run in $(seq 1 10); do
    ./test_bloom_user1 > "bloom-runs/run-$run.txt" || break
done
```

For a shorter walkthrough, run `./test_bloom_user_min`. It uses three hashes and inserts 1,000 values. Its random probes can overlap the inserted set, so use the main sweep for false positive measurements.

## Troubleshooting

- **Map creation fails** — Check BPF permissions and kernel support for the map type. The experiment needs no attached tracing program.
- **Rates differ between runs** — The test uses deterministic input ranges, but the kernel can choose a fresh hash seed for each map. Record the kernel and libbpf versions alongside results.
- **Unexpectedly low rates** — Check the bitmap allocation boundary before attributing the change to additional hashes.

## Further reading

- [Linux kernel documentation for Bloom filter maps](https://docs.kernel.org/bpf/map_bloom_filter.html)
- [Separate concurrency experiments](https://github.com/bevmmf/concurrent_bloom_filter) covering synchronization in a shared Bloom filter
