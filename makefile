# -------- config --------
TARGETS := test_bloom_user_min test_bloom_user1
SRCS    := $(addsuffix .c,$(TARGETS))

CFLAGS  := -O2 -Wall -Ilibbpf/include -Iuapi
LDLIBS  := libbpf/libbpf.a -lelf -lz
CC      ?= gcc
# ------------------------

.PHONY: all clean
all: $(TARGETS)


%: %.c libbpf/libbpf.a
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

# if no .a,compile
libbpf/libbpf.a:
	$(MAKE) -C libbpf/src BUILD_STATIC_ONLY=y libbpf.a

clean:
	rm -f $(TARGETS)
