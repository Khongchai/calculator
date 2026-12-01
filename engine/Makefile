CC = /usr/bin/clang
EMCC = /opt/homebrew/bin/emcc
WASM_OPT = /opt/homebrew/bin/wasm-opt
SOURCES = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
EXPORTS = _calc_alloc,_calc_free,_calc_eval,_calc_set_rate,_calc_clear_rates,_calc_set_date_format

all: test wasm wasm-test

build:
	mkdir -p build

build/native_test: $(SOURCES) $(HEADERS) tests/native_test.c | build
	$(CC) -std=c11 -O2 -Wall -Wextra -o $@ $(SOURCES) tests/native_test.c -lm

test: build/native_test
	./build/native_test tests/cases.txt

build/calc.wasm: $(SOURCES) $(HEADERS) | build
	$(EMCC) -std=c11 -O2 -sSTANDALONE_WASM -sPURE_WASI --no-entry -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1048576 -sEXPORTED_FUNCTIONS=$(EXPORTS) -o build/calc.unoptimized.wasm $(SOURCES)
	$(WASM_OPT) -Oz --enable-nontrapping-float-to-int --enable-bulk-memory --enable-sign-ext --enable-mutable-globals build/calc.unoptimized.wasm -o $@

wasm: build/calc.wasm

wasm-test: build/calc.wasm
	node tests/wasm_test.mjs tests/cases.txt

clean:
	rm -rf build

.PHONY: all test wasm wasm-test clean
