# Host (PC) test of the display code in ../../input, against a fake
# st7796 that draws into a framebuffer. Usage: make -C tests/host check
SRC  = ../../input
CC  ?= gcc
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Werror -I$(SRC) -I.
OBJS = $(SRC)/display.c $(SRC)/baby.c $(SRC)/apgar_timer.c $(SRC)/icons.c \
       $(SRC)/gfx.c $(SRC)/heat_indicator.c $(SRC)/text_console.c $(SRC)/cue_icons.c $(SRC)/panel.c

test_display: test_display.c fake_st7796.c $(OBJS) $(wildcard $(SRC)/*.h)
	$(CC) $(CFLAGS) -o $@ test_display.c fake_st7796.c $(OBJS) -lm

check: test_display
	./test_display

clean:
	rm -f test_display

.PHONY: check clean
