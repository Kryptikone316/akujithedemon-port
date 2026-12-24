CFLAGS ?= -O2 -Wall -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-parentheses -Isrc -Igen
SRC = src/main.c src/game.c src/data.c src/world.c src/diag.c src/debug.c src/hud.c src/input.c src/script.c src/ui.c src/flow.c src/font.c src/music.c src/gfx.c src/lang.c src/fs.c src/overlay.c src/vm.c src/plat_host.c gen/objs.c gen/dispatch.c
akuji_test: $(SRC) src/game.h src/vmcode.h gen/objs.h
	gcc $(CFLAGS) -o $@ $(SRC) -lm
