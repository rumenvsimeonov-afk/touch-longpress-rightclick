CFLAGS += -O2 -Wall -Wextra
LDLIBS += $(shell pkg-config --libs x11 xi xtst) -lm
CPPFLAGS += $(shell pkg-config --cflags x11 xi xtst)

all: touch-longpress-rightclick

touch-longpress-rightclick: touch-longpress-rightclick.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $< $(LDLIBS)

install: touch-longpress-rightclick
	install -D -m 0755 touch-longpress-rightclick /usr/local/bin/touch-longpress-rightclick
	install -D -m 0755 touch-longpress-rightclick-start /usr/local/bin/touch-longpress-rightclick-start

clean:
	rm -f touch-longpress-rightclick

.PHONY: all install clean
