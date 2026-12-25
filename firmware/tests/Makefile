CC ?= gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -g -I../core
SRC = ../core/arbiter.c ../core/crsf.c ../core/sbus.c ../core/pwm_guard.c

test: test_main
	./test_main

test_main: test_main.c $(SRC)
	$(CC) $(CFLAGS) -o $@ test_main.c $(SRC)

clean:
	rm -f test_main
