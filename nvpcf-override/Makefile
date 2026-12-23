CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror

.PHONY: all check clean

all: libnvpcf_override.so

libnvpcf_override.so: nvpcf_override.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $< -ldl

check: test_layouts
	./test_layouts

test_layouts: test_layouts.c nvpcf_override.c
	$(CC) $(CFLAGS) -o $@ $< -ldl

clean:
	rm -f libnvpcf_override.so test_layouts
