.PHONY: default clean

default:
	cc -std=c23 -O2 -Wall -Wextra `pkg-config --cflags --libs sdl3` -lSDL3_net -o victory victory.c

clean:
	rm -f victory
