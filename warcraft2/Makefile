.PHONY: default clean

default:
	cc -std=c23 -O2 -Wall -Wextra `pkg-config --cflags --libs sdl3 sdl3-net` -lm -o war2 war2.c

clean:
	rm -f war2
