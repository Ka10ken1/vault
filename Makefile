# make          build the app
# make run      build and run it
# make debug    build and run it with memory and undefined behavior checks
# make test     run the tests, with the same checks
# make check-timing   check that timing reveals no secrets (needs Clang)
# make format   apply the code style in .clang-format
# make clean    delete everything that was built

CFLAGS := -std=c11 -D_GNU_SOURCE -I. -O2 -g -Wall -Wextra -Wshadow -Werror -MMD -MP
CHECKS := -fsanitize=address,undefined -fno-sanitize-recover=all

UI_SOURCES := $(wildcard ui/*.c ui/*/*.c)
CRYPTO_SOURCES := $(wildcard crypto/*.c)
STORE_SOURCES := $(wildcard store/*.c)
APP_SOURCES := $(wildcard app/*.c)
TEST_SOURCES := $(wildcard tests/test_*.c)
# Everything but main, so that tests can use it.
LIBRARY_SOURCES := $(filter-out app/main.c,$(APP_SOURCES)) $(UI_SOURCES) $(CRYPTO_SOURCES) $(STORE_SOURCES)

RELEASE_OBJECTS := $(patsubst %.c,build/release/%.o,app/main.c $(LIBRARY_SOURCES))
DEBUG_OBJECTS := $(patsubst %.c,build/debug/%.o,app/main.c $(LIBRARY_SOURCES))
LIBRARY_DEBUG_OBJECTS := $(patsubst %.c,build/debug/%.o,$(LIBRARY_SOURCES))
TESTS := $(patsubst %.c,build/debug/%,$(TEST_SOURCES))

build/vault: $(RELEASE_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

build/vault-debug: $(DEBUG_OBJECTS)
	$(CC) $(CFLAGS) $(CHECKS) -o $@ $^

$(TESTS): build/debug/%: build/debug/%.o $(LIBRARY_DEBUG_OBJECTS)
	$(CC) $(CFLAGS) $(CHECKS) -o $@ $^

build/release/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

build/debug/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(CHECKS) -c -o $@ $<

run: build/vault
	./build/vault

# The app keeps other programs out of its memory, which includes the leak checker.
debug: build/vault-debug
	ASAN_OPTIONS=detect_leaks=0 ./build/vault-debug

test: $(TESTS)
	@for test in $(TESTS); do ./$$test || exit 1; done

# See tests/timing_check.c for why there are two.
TIMING_SOURCES := tests/timing_check.c $(filter-out crypto/random.c crypto/argon2id.c,$(CRYPTO_SOURCES))
TIMING_FLAGS := -std=c11 -D_GNU_SOURCE -I. -O2 -g

build/timing-branches: $(TIMING_SOURCES) $(wildcard crypto/*.h) tests/timing_check_functions.txt
	@mkdir -p $(@D)
	clang $(TIMING_FLAGS) -fsanitize=dataflow -mllvm -dfsan-conditional-callbacks=1 \
		-fsanitize-ignorelist=tests/timing_check_functions.txt -o $@ $(TIMING_SOURCES)

build/timing-lookups: $(TIMING_SOURCES) $(wildcard crypto/*.h)
	@mkdir -p $(@D)
	clang $(TIMING_FLAGS) -fsanitize=memory -fno-sanitize-memory-param-retval -o $@ $(TIMING_SOURCES)

check-timing: build/timing-branches build/timing-lookups
	./build/timing-branches
	./build/timing-lookups

format:
	clang-format -i $$(find app crypto store ui tests -name '*.[ch]')

clean:
	rm -rf build

.PHONY: run debug test check-timing format clean
.SECONDARY:

-include $(shell find build -name '*.d' 2>/dev/null)
