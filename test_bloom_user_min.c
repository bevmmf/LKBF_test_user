#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <bpf/bpf.h>
#include <bpf/libbpf.h>

int main(void)
{
    /* 1. Create a Bloom filter map */
    LIBBPF_OPTS(bpf_map_create_opts, opts,
        .map_extra = 3 /* use 3 hash functions */
    );

    int map_fd = bpf_map_create(BPF_MAP_TYPE_BLOOM_FILTER,
                                NULL,          /* anonymous map */
                                0,             /* key_size must be 0 */
                                sizeof(int),   /* value_size */
                                10000,         /* max number of bits */
                                &opts);
    if (map_fd < 0) {
        perror("Failed to create Bloom filter map");
        return 1;
    }
    printf("Bloom filter map created successfully, fd=%d\n", map_fd);

    /* 2. Insert 1,000 elements */
    for (int i = 0; i < 1000; ++i) {
        int val = i;
        if (bpf_map_update_elem(map_fd, NULL, &val, BPF_ANY) != 0)
            fprintf(stderr, "Failed to insert value %d: %s\n", val, strerror(errno));
    }
    printf("Inserted 1,000 elements into the Bloom filter\n");

    /* 3. Query 1,001 elements */
    for (int i = 0; i < 1001; ++i) {
        int q = i;
        int ret = bpf_map_lookup_elem(map_fd, NULL, &q);
        if (ret == 0)
            printf("Value %d may be present (lookup returned 0)\n", q);
        else if (ret == -ENOENT)
            printf("Value %d is definitely not present (lookup returned -ENOENT)\n", q);
        else
            printf("Error querying value %d: ret=%d (%s)\n", q, ret, strerror(errno));
    }

    /* 4. Measure false positive rate */
    const int test_size = 100000;
    int false_pos = 0;
    clock_t start = clock();
    for (int i = 0; i < test_size; ++i) {
        int val = rand();  /* random value likely not inserted */
        if (bpf_map_lookup_elem(map_fd, NULL, &val) == 0)
            false_pos++;
    }
    clock_t end = clock();
    double elapsed = (double)(end - start) / CLOCKS_PER_SEC;
    printf("Performed %d lookups in %.3f seconds, false positives: %d (%.4f%%)\n",
           test_size, elapsed, false_pos,
           100.0 * false_pos / test_size);

    close(map_fd);
    return 0;
}
