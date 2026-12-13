CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O0 -g
SRC = src/main.c src/lexer.c src/parser.c src/codegen.c
ifneq ($(SIM),)
export PATH := $(abspath $(SIM))/misc:$(abspath $(SIM))/pipe:$(PATH)
endif

minicc: $(SRC) src/minic.h src/lexer.h
	$(CC) $(CFLAGS) $(SRC) -o $@

.PHONY: test
test: minicc
	python3 tests/check.py
