CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2 -Iinclude
LDFLAGS :=

CORE := src/mw_keys.c src/mw_session.c src/mw_sin.c \
        src/mw_font.c src/mw_font_data.c src/mw_draw.c

.PHONY: all font test preview clean

all: test preview

font:
	python3 tools/gen_font.py

host/test_mw: $(CORE) host/test_mw.c include/*.h
	$(CC) $(CFLAGS) -o $@ $(CORE) host/test_mw.c $(LDFLAGS)

host/preview: $(CORE) host/preview.c include/*.h
	$(CC) $(CFLAGS) -o $@ $(CORE) host/preview.c $(LDFLAGS)

test: host/test_mw
	./host/test_mw

preview: host/preview
	mkdir -p preview-frames
	./host/preview preview-frames
	python3 tools/ppm_to_png.py preview-frames

clean:
	rm -f host/test_mw host/preview
	rm -rf preview-frames
