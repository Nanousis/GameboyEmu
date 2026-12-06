
CC := clang
EMCC := emcc

TARGET := gameboy

SRC_DIR := src
INC_DIR := include
BUILD_DIR := build
WEB_DIR := web

ROM := roms/pokemon_red.gb
ROM_VFS := /pokemon_red.gb
FRONTEND_DIR := frontend
SHELL_FILE := $(FRONTEND_DIR)/shell.html
# ==================================================
# Source files
# ==================================================

SRCS := $(shell find $(SRC_DIR) -name '*.c')

DEBUG_OBJS := $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/debug/%.o)
RELEASE_OBJS := $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/release/%.o)

DEPS := $(DEBUG_OBJS:.o=.d) $(RELEASE_OBJS:.o=.d)

# ==================================================
# Native SDL2 configuration
# ==================================================

SDL_CFLAGS := $(shell sdl2-config --cflags)
SDL_LIBS := $(shell sdl2-config --libs)

CFLAGS := -std=c2x \
          -I$(INC_DIR) \
          $(SDL_CFLAGS)

DEBUG_FLAGS := -O0 -g3 \
               -fsanitize=address,undefined \
               -fno-omit-frame-pointer

RELEASE_FLAGS := -O2 -DNDEBUG -g

DEBUG_LDFLAGS := -fsanitize=address,undefined

LDFLAGS := $(SDL_LIBS)

# ==================================================
# WebAssembly configuration
# ==================================================

WEB_FLAGS := -std=gnu23 \
             -I$(INC_DIR) \
             --use-port=sdl2 \
             --preload-file $(ROM)@$(ROM_VFS) \
             --shell-file $(SHELL_FILE) \
             -sALLOW_MEMORY_GROWTH=1 \
             -sSTACK_SIZE=65536 \
             -lidbfs.js \
             -sFORCE_FILESYSTEM=1 \
			 -sSTACK_OVERFLOW_CHECK=2 \
             -sEXPORTED_RUNTIME_METHODS='["FS","IDBFS","addRunDependency","removeRunDependency"]'

WEB_RELEASE_FLAGS := -O3 -flto -DNDEBUG

WEB_DEBUG_FLAGS := -O0 -g \
                   -sASSERTIONS=2 \
                   -sSAFE_HEAP=1 \
                   -sSTACK_OVERFLOW_CHECK=2

# ==================================================
# Targets
# ==================================================

.PHONY: all debug release web web-debug \
        run run-debug run-web clean rebuild

all: release

# ==================================================
# Native release build
# ==================================================

release: $(TARGET)

$(TARGET): $(RELEASE_OBJS)
	$(CC) $(RELEASE_OBJS) $(LDFLAGS) -o $@

$(BUILD_DIR)/release/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(RELEASE_FLAGS) -MMD -MP -c $< -o $@

# ==================================================
# Native debug build
# ==================================================

debug: $(TARGET)-debug

$(TARGET)-debug: $(DEBUG_OBJS)
	$(CC) $(DEBUG_OBJS) $(LDFLAGS) $(DEBUG_LDFLAGS) -o $@

$(BUILD_DIR)/debug/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEBUG_FLAGS) -MMD -MP -c $< -o $@

# ==================================================
# WebAssembly release build
# ==================================================

web:
	@mkdir -p $(WEB_DIR)/release
	$(EMCC) $(SRCS) $(WEB_FLAGS) \
		$(WEB_RELEASE_FLAGS) \
		-o $(WEB_DIR)/release/$(TARGET).html
	cp $(FRONTEND_DIR)/style.css $(WEB_DIR)/release/
	cp $(FRONTEND_DIR)/app.js $(WEB_DIR)/release/

# ==================================================
# WebAssembly debug build
# ==================================================

web-debug:
	@mkdir -p $(WEB_DIR)/debug
	$(EMCC) $(SRCS) $(WEB_FLAGS) \
		$(WEB_DEBUG_FLAGS) \
		-o $(WEB_DIR)/debug/$(TARGET).html
	cp $(FRONTEND_DIR)/style.css $(WEB_DIR)/debug/
	cp $(FRONTEND_DIR)/app.js $(WEB_DIR)/debug/

# ==================================================
# Run targets
# ==================================================

run: release
	./$(TARGET) $(ROM)

run-debug: debug
	./$(TARGET)-debug $(ROM)

run-web:
	python3 -m http.server 8000 --bind 0.0.0.0 --directory $(WEB_DIR)
# ==================================================
# Maintenance
# ==================================================

clean:
	rm -rf $(BUILD_DIR) $(WEB_DIR) $(TARGET) $(TARGET)-debug

rebuild:
	$(MAKE) clean
	$(MAKE) all

-include $(DEPS)
