#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <SDL2/SDL.h>

// --- CHIP-8 Machine State ---
unsigned char memory[4096];     // 4K RAM
unsigned char V[16];            // 16 8-bit registers (V0-VF)
unsigned short I;               // Index register
unsigned short pc;              // Program counter

unsigned char gfx[64 * 32];     // Graphics buffer (2048 pixels)
unsigned short stack[16];       // Stack for subroutines
unsigned short sp;              // Stack pointer

unsigned char key[16];          // Keypad state
unsigned char delay_timer;
unsigned char sound_timer;

unsigned char chip8_fontset[80] = {
  0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
  0x20, 0x60, 0x20, 0x20, 0x70, // 1
  0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
  0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
  0x90, 0x90, 0xF0, 0x10, 0x10, // 4
  0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
  0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
  0xF0, 0x10, 0x20, 0x40, 0x40, // 7
  0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
  0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
  0xF0, 0x90, 0xF0, 0x90, 0x90, // A
  0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
  0xF0, 0x80, 0x80, 0x80, 0xF0, // C
  0xE0, 0x90, 0x90, 0x90, 0xE0, // D
  0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
  0xF0, 0x80, 0xF0, 0x80, 0x80  // F
};

void initialize() {
    pc = 0x200; // Program starts at 0x200
    I = 0;
    sp = 0;
    delay_timer = 0;
    sound_timer = 0;

    memset(memory, 0, 4096);
    memset(V, 0, 16);
    memset(gfx, 0, 64 * 32);
    memset(stack, 0, 16 * 2);

    // Load font set into memory
    for (int i = 0; i < 80; ++i)
        memory[i] = chip8_fontset[i];
}

void load_rom(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Error: Could not open ROM file %s\n", filename);
        exit(1);
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);

    fread(&memory[0x200], 1, size, file);
    fclose(file);
}

void emulate_cycle() {
    // Fetch opcode
    unsigned short opcode = memory[pc] << 8 | memory[pc + 1];

    unsigned short x = (opcode & 0x0F00) >> 8;
    unsigned short y = (opcode & 0x00F0) >> 4;

    // Decode and Execute Opcode
    switch (opcode & 0xF000) {
        case 0x0000:
            switch (opcode & 0x00FF) {
                case 0x00E0: // CLS
                    memset(gfx, 0, 64 * 32);
                    pc += 2;
                    break;
                case 0x00EE: // RET
                    pc = stack[--sp];
                    pc += 2;
                    break;
                default:
                    printf("Unknown opcode [0x0000]: 0x%X\n", opcode);
                    pc += 2;
            }
            break;

        case 0x1000: // JP addr
            pc = opcode & 0x0FFF;
            break;

        case 0x2000: // CALL addr
            stack[sp++] = pc;
            pc = opcode & 0x0FFF;
            break;

        case 0x6000: // LD Vx, byte
            V[x] = opcode & 0x00FF;
            pc += 2;
            break;

        case 0x7000: // ADD Vx, byte
            V[x] += opcode & 0x00FF;
            pc += 2;
            break;
        
        case 0xA000: // LD I, addr
            I = opcode & 0x0FFF;
            pc += 2;
            break;

        case 0xD000: // DRW Vx, Vy, nibble
        {
            unsigned short height = opcode & 0x000F;
            unsigned short pixel;
            V[0xF] = 0;
            for (int yline = 0; yline < height; yline++) {
                pixel = memory[I + yline];
                for (int xline = 0; xline < 8; xline++) {
                    if ((pixel & (0x80 >> xline)) != 0) {
                        int index = (V[x] + xline + ((V[y] + yline) * 64)) % 2048;
                        if (gfx[index] == 1) V[0xF] = 1;
                        gfx[index] ^= 1;
                    }
                }
            }
            pc += 2;
        }
        break;

        // ... Other opcodes would be implemented here (FX1E, FX29, etc.)
        default:
            printf("Unknown opcode: 0x%X\n", opcode);
            pc += 2;
    }
}

int main(int argc, char** argv) {
    if (argc != 2) {
        printf("Usage: %s <ROM file>\n", argv[0]);
        return 1;
    }

    initialize();
    load_rom(argv[1]);

    SDL_Window* window = NULL;
    SDL_Renderer* renderer = NULL;
    SDL_Init(SDL_INIT_VIDEO);
    SDL_CreateWindowAndRenderer(640, 320, 0, &window, &renderer);
    SDL_RenderSetLogicalSize(renderer, 64, 32);

    SDL_Event e;
    int quit = 0;
    while (!quit) {
        emulate_cycle();

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) quit = 1;
        }
        
        // --- Drawing ---
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        for (int i = 0; i < 64 * 32; i++) {
            if (gfx[i]) {
                SDL_RenderDrawPoint(renderer, i % 64, i / 64);
            }
        }
        SDL_RenderPresent(renderer);

        SDL_Delay(2); // Controls the speed of the emulation
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}