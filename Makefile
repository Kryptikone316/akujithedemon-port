CFLAGS ?= -O2 -Wall -Wno-unused-function
SRC = src/main.c src/data.c src/world.c src/player.c src/hud.c src/gfx.c src/vm.c
akuji_test: $(SRC) src/game.h
	gcc $(CFLAGS) -o $@ $(SRC) -lm
