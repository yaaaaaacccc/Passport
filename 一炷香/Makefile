CC ?= gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2 -Iinclude
LDFLAGS :=

CORE := src/yzx_keys.c src/yzx_session.c src/yzx_geom.c src/yzx_sin.c \
        src/yzx_draw.c src/yzx_font.c src/yzx_font_data.c \
        src/yzx_bg_desk.c src/yzx_bg_burned.c
PREVIEW_SRC := $(CORE) host/preview.c
TEST_SRC := $(CORE) host/test_yzx.c

.PHONY: all test preview font rle clean

all: test preview

src/yzx_font_data.c: tools/gen_font.py include/yzx_strings.h
	python3 tools/gen_font.py

host/preview: $(PREVIEW_SRC) include/yzx_config.h include/yzx_draw.h include/yzx_session.h
	$(CC) $(CFLAGS) -o $@ $(PREVIEW_SRC) $(LDFLAGS)

host/test_yzx: $(TEST_SRC) include/yzx_config.h
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC) $(LDFLAGS)

test: host/test_yzx
	./host/test_yzx

preview: host/preview src/yzx_bg_rle.c
	mkdir -p preview-frames
	./host/preview ppm cold preview-frames/idle.ppm
	./host/preview ppm burning preview-frames/burning.ppm 5400
	./host/preview ppm paused preview-frames/paused.ppm
	./host/preview ppm burned preview-frames/burned.ppm
	./host/preview ppm ignite preview-frames/ignite.ppm
	./host/preview ppm setting preview-frames/setting.ppm
	mkdir -p preview-frames/smoke preview-frames/ignite
	./host/preview frames preview-frames/smoke 36
	./host/preview ignite-frames preview-frames/ignite 16

clean:
	rm -f host/preview host/test_yzx
	rm -rf preview-frames
