CC = gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -I中间层
FRONTEND := $(wildcard src/frontend/*.c)
BACKEND := $(wildcard src/backend/*.c)
HEADERS := $(wildcard 中间层/*.h src/frontend/*.h src/backend/*.h)

minicc: src/main.c $(FRONTEND) $(BACKEND) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) -o $@

.PHONY: test-frontend clean
test-frontend: tests/test_frontend.c $(FRONTEND) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc/frontend $(filter %.c,$^) -o test_frontend
	./test_frontend

clean:
	$(RM) minicc test_frontend
