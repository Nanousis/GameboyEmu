#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "cpu.h"
#include "bus.h"
#include <SDL.h>
#include <stdbool.h>
#define WIDTH 160
#define HEIGHT 144
#define SCALE 4

#define GB_CLOCK_HZ         4194304.0
#define GB_CYCLES_PER_FRAME 70224.0

#define GB_FRAME_TIME \
    (GB_CYCLES_PER_FRAME / GB_CLOCK_HZ)


static double get_time(void)
{
    return (double)SDL_GetPerformanceCounter() /
           (double)SDL_GetPerformanceFrequency();
}

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

typedef struct Performance {
    unsigned callbacks;
    unsigned rendered_frames;
    unsigned emulated_frames;

    double emulation_time;
    double render_time;
    double last_update;
} Performance;

static Performance perf = {0};


typedef struct rom_file {
    uint8_t *data;
    size_t size;
    char *name;
} rom_file; 

typedef struct SoC {
    CPU cpu;
    Bus bus;
} SoC;
typedef struct Emulator {
    SoC soc;

    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;

    bool rom_loaded;
    bool running;
    char save_file_path[128];

    double last_time;
    double accumulator;
    double last_save_time;
    double speed_multiplier;
} Emulator;
static uint32_t framebuffer[HEIGHT][WIDTH];
static Emulator emu;
char * GetFileName(char *file) {
    int len = strlen(file);
    char *filename = calloc(sizeof(char), len+1);
    for(int i = 0; i<len-3; i++) {
        filename[i] = file[i];
    }
    return filename;
}


rom_file Init_ROM(char *name){
    FILE *file = fopen(name, "rb");
    rom_file rom_data = {NULL, 0, NULL};

    char *file_name = GetFileName(name);
    printf("Loading ROM: %s\n", file_name);
    rom_data.name = file_name;

    if (file == NULL) {
        perror("fopen");
        return rom_data;
    }
    
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);

    if (size < 0) {
        perror("ftell");
        fclose(file);
        return rom_data;
    }

    size_t rom_size = (size_t)size;

    uint8_t *rom = malloc(rom_size);

    if (!rom) {
        fclose(file);
        return rom_data;
    }

    size_t bytes_read =
        fread(
            rom,
            1,
            rom_size,
            file
        );
    if (bytes_read != rom_size) {
        fprintf(stderr, "Failed to read entire ROM\n");

        free(rom);
        fclose(file);

        return rom_data;
    }

    fclose(file);
    rom_data.data = rom;
    rom_data.size = rom_size;
    return rom_data;
}

bool Init_SoC(SoC *soc, rom_file rom_data)
{
    memset(soc, 0, sizeof(*soc));

    reset(&soc->cpu);
    reset_bus(&soc->bus);

    soc->bus.memory = calloc(0x10000, 1);

    if (!soc->bus.memory) {
        free(rom_data.data);
        return false;
    }

    if (!cartridge_init(
            &soc->bus.cartridge,
            rom_data.data,
            rom_data.size)) {

        fprintf(stderr, "Failed to initialize cartridge\n");

        free(soc->bus.memory);
        free(rom_data.data);

        soc->bus.memory = NULL;

        return false;
    }

    return true;
}

static bool load_rom(const char *path)
{
    rom_file rom_data = Init_ROM(path);

    if (!rom_data.data || rom_data.size == 0) {
        fprintf(stderr, "Failed to load ROM\n");
        free(rom_data.data);
        free(rom_data.name);
        return false;
    }

    if (!Init_SoC(&emu.soc, rom_data)) {
        fprintf(stderr, "Failed to initialize SoC\n");
        free(rom_data.name);
        return false;
    }

#ifdef __EMSCRIPTEN__

    const char *name = strrchr(rom_data.name, '/');
    name = name ? name + 1 : rom_data.name;

    snprintf(
        emu.save_file_path,
        sizeof(emu.save_file_path),
        "/saves/%s.sav",
        name
    );

#else

    snprintf(
        emu.save_file_path,
        sizeof(emu.save_file_path),
        "%s.sav",
        rom_data.name
    );

#endif

    cartridge_load_save(
        &emu.soc.bus.cartridge,
        emu.save_file_path
    );

    emu.last_time = get_time();
    emu.accumulator = 0.0;
    emu.last_save_time = get_time();

    emu.rom_loaded = true;

    printf("ROM loaded successfully: %s\n", path);

    free(rom_data.name);

    return true;
}
#ifdef __EMSCRIPTEN__

EMSCRIPTEN_KEEPALIVE
int web_load_rom(const char *path)
{
    if (emu.rom_loaded)
        return 0;

    return load_rom(path) ? 1 : 0;
}

#endif


void Destroy_SoC(SoC *soc) {
    cartridge_destroy(&soc->bus.cartridge);
    free(soc->bus.memory);
    free(soc->bus.cartridge.rom);
    free(soc->bus.cartridge.ram);
}

static void handle_events(Emulator *emu)
{
    SDL_Event event;

    while (SDL_PollEvent(&event)) {

        if (event.type == SDL_QUIT) {
            emu->running = false;
        }

        else if (event.type == SDL_KEYDOWN ||
                 event.type == SDL_KEYUP) {

            bool pressed = event.type == SDL_KEYDOWN;

            switch (event.key.keysym.sym) {

                case SDLK_RIGHT:
                    emu->soc.bus.joypad.right = pressed;
                    break;

                case SDLK_LEFT:
                    emu->soc.bus.joypad.left = pressed;
                    break;

                case SDLK_UP:
                    emu->soc.bus.joypad.up = pressed;
                    break;

                case SDLK_DOWN:
                    emu->soc.bus.joypad.down = pressed;
                    break;

                case SDLK_z:
                    emu->soc.bus.joypad.a = pressed;
                    break;

                case SDLK_x:
                    emu->soc.bus.joypad.b = pressed;
                    break;

                case SDLK_BACKSPACE:
                    emu->soc.bus.joypad.select = pressed;
                    break;

                case SDLK_RETURN:
                    emu->soc.bus.joypad.start = pressed;
                    break;

                case SDLK_ESCAPE:
                    if (pressed)
                        emu->running = false;
                    break;
            }
        }
    }
}
static void emulate_frame(Emulator *emu)
{
    SoC *soc = &emu->soc;

    while (!soc->bus.ppu.render_frame) {
        tick(&soc->cpu, &soc->bus);
    }

    soc->bus.ppu.render_frame = 0;
}
static void render_frame(Emulator *emu)
{
    SDL_UpdateTexture(
        emu->texture,
        NULL,
        emu->soc.bus.ppu.framebuffer,
        WIDTH * sizeof(uint32_t)
    );

    SDL_RenderClear(emu->renderer);

    SDL_RenderCopy(
        emu->renderer,
        emu->texture,
        NULL,
        NULL
    );

    SDL_RenderPresent(emu->renderer);
}

static void save_game(Emulator *emu)
{
    if (!emu->soc.bus.cartridge.has_battery)
        return;

    if (!cartridge_save(
            &emu->soc.bus.cartridge,
            emu->save_file_path)) {

        fprintf(stderr, "Failed to save cartridge RAM\n");
        return;
    }

#ifdef __EMSCRIPTEN__

    EM_ASM({
        Module.FS.syncfs(false, function (err) {
            if (err) {
                console.error("Save failed:", err);
            } else {
                console.log("Save persisted to IndexedDB");
            }
        });
    });

#endif
}
static void cleanup(Emulator *emu)
{
    if (emu->rom_loaded) {
        save_game(emu);
        Destroy_SoC(&emu->soc);
    }

    SDL_DestroyTexture(emu->texture);
    SDL_DestroyRenderer(emu->renderer);
    SDL_DestroyWindow(emu->window);

    SDL_Quit();
}

static void main_loop(void *arg)
{
    Emulator *emu = arg;

    handle_events(emu);

    if (!emu->running) {
#ifdef __EMSCRIPTEN__
        emscripten_cancel_main_loop();
        cleanup(emu);
#endif
        return;
    }
    if (!emu->rom_loaded) {
        emu->last_time = get_time();
        return;
    }
    double now = get_time();
    double elapsed = now - emu->last_time;

    emu->last_time = now;

    if (elapsed > 0.1)
        elapsed = 0.1;

    emu->accumulator += elapsed * emu->speed_multiplier;

    bool frame_ready = false;

    while (emu->accumulator >= GB_FRAME_TIME) {

        emulate_frame(emu);

        emu->accumulator -= GB_FRAME_TIME;

        frame_ready = true;
    }

    if (frame_ready)
        render_frame(emu);
    if (now - emu->last_save_time >= 5.0) {

        save_game(emu);

        emu->last_save_time = now;
    }
}
#ifdef __EMSCRIPTEN__

typedef enum {
    GB_RIGHT,
    GB_LEFT,
    GB_UP,
    GB_DOWN,
    GB_A,
    GB_B,
    GB_SELECT,
    GB_START
} GB_Button;

EMSCRIPTEN_KEEPALIVE
void set_button(int button, int pressed)
{
    bool state = pressed != 0;

    switch (button) {
        case GB_RIGHT:
            emu.soc.bus.joypad.right = state;
            break;

        case GB_LEFT:
            emu.soc.bus.joypad.left = state;
            break;

        case GB_UP:
            emu.soc.bus.joypad.up = state;
            break;

        case GB_DOWN:
            emu.soc.bus.joypad.down = state;
            break;

        case GB_A:
            emu.soc.bus.joypad.a = state;
            break;

        case GB_B:
            emu.soc.bus.joypad.b = state;
            break;

        case GB_SELECT:
            emu.soc.bus.joypad.select = state;
            break;

        case GB_START:
            emu.soc.bus.joypad.start = state;
            break;
    }
}
EMSCRIPTEN_KEEPALIVE
void set_speed(double multiplier)
{
    if (multiplier < 1.0)
        multiplier = 1.0;

    if (multiplier > 8.0)
        multiplier = 8.0;

    emu.speed_multiplier = multiplier;
}

#endif

int main(int argc, char *argv[]) {

    char *rom_path;
    #ifdef __EMSCRIPTEN__

        rom_path = argc >= 2 ? argv[1] : "/pokemon_red.gb";

    #else

        if (argc < 2) {
            fprintf(stderr,
                    "Usage: %s <rom.gb>\n", argv[0]);

            return 1;
        }

        rom_path = argv[1];

    #endif

    // rom_file rom_data = Init_ROM(rom_path);
    // if (!rom_data.data || rom_data.size == 0) {
    //     fprintf(stderr, "Failed to load ROM\n");
    //     return 1;
    // }


    // SDL STUFF

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow(
        "Game Boy Emulator",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WIDTH * SCALE,
        HEIGHT * SCALE,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );

    if (!window) {
        fprintf(stderr, "Window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    #ifdef __EMSCRIPTEN__
        Uint32 renderer_flags = SDL_RENDERER_ACCELERATED;
    #else
        Uint32 renderer_flags = SDL_RENDERER_ACCELERATED |
                                SDL_RENDERER_PRESENTVSYNC;
    #endif

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window, -1, renderer_flags
    );
    // SDL_Renderer *renderer = SDL_CreateRenderer(
    //     window, -1,
    // );

    if (!renderer) {
        fprintf(stderr, "Renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_RenderSetLogicalSize(renderer, WIDTH, HEIGHT);

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        WIDTH,
        HEIGHT
    );

    if (!texture) {
        fprintf(stderr, "Texture: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);


    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            framebuffer[y][x] =y;
        }
    }
    // Copy CPU framebuffer to SDL texture.
    SDL_UpdateTexture(
        texture,
        NULL,
        framebuffer,
        WIDTH * sizeof(uint32_t)
    );

    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);

    emu.window   = window;
    emu.renderer = renderer;
    emu.texture  = texture;
    emu.running  = true;
    emu.last_save_time = get_time();
    emu.last_time = get_time();
    emu.accumulator = 0.0;
    emu.speed_multiplier = 1.0;
    perf.last_update = get_time();

#ifdef __EMSCRIPTEN__

    // Wait for JavaScript to supply a ROM.

    emscripten_set_main_loop_arg(
        main_loop,
        &emu,
        0,
        1
    );

#else

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <rom.gb>\n", argv[0]);
        return 1;
    }

    if (!load_rom(argv[1]))
        return 1;

    while (emu.running) {
        main_loop(&emu);
        SDL_Delay(1);
    }

    cleanup(&emu);

#endif

return 0;
}