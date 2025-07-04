#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <bpf/bpf.h>
#include <bpf/libbpf.h>

#define MAX_ENTRIES 10000   /* decides bit‑array length */
#define N_INSERT     15000   /* elements inserted */
#define TEST_QUERIES 100000 /* negatives to estimate FPR */
#define K_MAX            15 /* sweep k = 1..15 */

static int create_bloom(int k, int max_entries)
{
    LIBBPF_OPTS(bpf_map_create_opts, opts, .map_extra = k);
    int map_fd = bpf_map_create(BPF_MAP_TYPE_BLOOM_FILTER, 
                            NULL,        // map name
                            0,           // key_size   
                            sizeof(int), // value_size
                            max_entries, 
                            &opts);
    if (map_fd < 0)
        perror("Bloom Filter map creation failed");
    return map_fd;
}

static void insert_elements(int fd, int n)
{
    for (int i = 0; i < n; i++) {
        int val = i;
        if (bpf_map_update_elem(fd, NULL, &val, BPF_ANY) != 0) {
            fprintf(stderr, "insert %d failed: %s\n", val, strerror(errno));
            exit(EXIT_FAILURE);
        }
    }
}

static double measure_fpr(int fd, int n, int test_nr)
{
    int false_pos = 0;
    for (int i = n; i < n + test_nr; i++) {
        int val = i + 123456;             /* ensure value not inserted */
        int ret = bpf_map_lookup_elem(fd, NULL, &val);
        if (ret == 0)
            false_pos++;
        else if (ret != -ENOENT) {
            fprintf(stderr, "lookup error ret=%d errno=%s\n", ret, strerror(errno));
            exit(EXIT_FAILURE);
        }
    }
    return 100.0 * false_pos / TEST_QUERIES;
}

int main(void)
{
    srand(time(NULL));
    printf("Fixed m implied by max_entries=%d, n=%d inserted\n", MAX_ENTRIES, N_INSERT);
    printf("False-positive-rate (%%)\n");

    for (int k = 1; k <= K_MAX; k++) {
        int fd = create_bloom(k,MAX_ENTRIES);
        if (fd < 0) {
            perror("bpf_map_create");
            return 1;
        }
        insert_elements(fd, N_INSERT);
        double fpr = measure_fpr(fd, N_INSERT, TEST_QUERIES);
        printf("%.5f\n", fpr);
        close(fd);
    }
    return 0;
}
