.PHONY: default clean

default:
	cc -std=c23 -O2 -Wall -Wextra `pkg-config --cflags --libs sdl3 sdl3-net` -lm -o war1 war1.c

clean:
	rm -f war1
