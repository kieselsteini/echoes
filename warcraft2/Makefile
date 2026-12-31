.PHONY: default test clean

default:
	cc -std=c23 -O2 -Wall -Wextra `pkg-config --cflags --libs sdl3 sdl3-net` -lm -o war2 war2.c

# needs the data of the full version, for example: make test DATA=/path/to/WAR2
DATA = DOS
test:
	sh tests/run.sh "$(DATA)"

clean:
	rm -f war2
	rm -rf tests/build
