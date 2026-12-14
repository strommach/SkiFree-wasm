CLANG ?= /opt/homebrew/opt/llvm@22/bin/clang
WASM_LD ?= $(HOME)/.rustup/toolchains/stable-aarch64-apple-darwin/lib/rustlib/aarch64-apple-darwin/bin/rust-lld

CFLAGS = --target=wasm32 -O2 -Wall -Wextra -fno-builtin
LDFLAGS = -flavor wasm --no-entry --export-dynamic --initial-memory=10485760

.PHONY: all clean serve

all: web/skifree.wasm

src/assets.o: src/assets.c src/assets.h
	$(CLANG) $(CFLAGS) -c src/assets.c -o src/assets.o

src/skifree.o: src/skifree.c src/assets.h
	$(CLANG) $(CFLAGS) -c src/skifree.c -o src/skifree.o

web/skifree.wasm: src/assets.o src/skifree.o
	$(WASM_LD) $(LDFLAGS) src/assets.o src/skifree.o -o web/skifree.wasm

serve: all
	@echo "Serving SkiFree WASM at http://localhost:8080"
	python3 -m http.server 8080 --directory web

clean:
	rm -f src/*.o web/skifree.wasm
