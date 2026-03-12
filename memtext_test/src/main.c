#define F256LIB_IMPLEMENTATION
#include "f256lib.h"
#include <stdio.h>
#include <string.h>

#include "../src/input.h"
#include "../src/input_handler.h"

uint8_t test_character[8] = {
    0xF0, // 11110000
    0xF0, // 11110000
    0xF0, // 11110000
    0xF0, // 11110000
    0x0F, // 00001111
    0x0F, // 00001111
    0x0F, // 00001111
    0x0F  // 00001111
}; // 4x4 checkerboard pattern for testing

void memtext_copy_font(void) {
    // copy to font bank 0
    for (uint16_t i = 0; i < 2048; i++) {
        POKE(MMU_IO_CTRL,0x01); // IO PAGE 1 
        uint8_t char_byte = PEEK(0xC000 + i);          
        POKE(MMU_IO_CTRL,0x09); // IO PAGE 5 (page bits 3,1,0)
        POKE(0xC000 + i, char_byte);
    }
    // set memtext char 128 to test pattern - already in page 5.
    for (uint16_t i = 0; i < 8; i++) {
        POKE(0xC000 + 8*128 + i, test_character[i]);
    }

    POKE(MMU_IO_CTRL,0x00); // IO PAGE 0
}

const uint16_t text_color = 0x0101; // color index 1 for both fg and bg
const uint16_t test_pattern_color = 0x0202; // color index 2 for both fg and bg

// setup LUTs for index 1 and 2
void memtext_set_color_lut(void) {
    // Colors are BGRA order
    // copy to MEMTEXT Color LUT
    // test colors: red, green, blue, white, cyan, magenta, yellow

    uint8_t test_colors[7][4] = {
        {180, 180, 180, 255},    // light gray (BGRA)
        {50, 50, 50, 255},     // dark gray (BGRA)
        {255, 0, 0, 255},     // blue (BGRA)
        {255, 255, 255, 255}, // white (BGRA)
        {255, 255, 0, 255},   // cyan (BGRA)
        {255, 0, 255, 255},   // magenta (BGRA)
        {0, 255, 255, 255}    // yellow (BGRA)
    };

    POKE(MMU_IO_CTRL, 0x08);  // IO PAGE 4 (bits 3,1,0)

    // two luts of FG/BG colors ordered FG0, FG1, BG0, BG1 starting at C000

    for (uint8_t j = 0; j < 4; j++) {
        // write to foreground bank 0 and 1.
        // Color for LUT index 1
        POKE(0xC004 + j, test_colors[0][j]); // FG0 set to light grey
        POKE(0xC404 + j, test_colors[0][j]); // FG1 set to light grey

        // write to background bank 0 and 1.
        POKE(0xC804 + j, test_colors[1][j]); // BG0 set to dark grey
        POKE(0xCC04 + j, test_colors[1][j]); // BG1 set to dark grey       

        // Color for LUT index 2
        POKE(0xC008 + j, test_colors[3][j]); // FG0 set to white for testing
        POKE(0xC408 + j, test_colors[6][j]); // FG1 set to yellow for testing

        // write to background bank 0 and 1.
        POKE(0xC808 + j, test_colors[2][j]); // BG0 set to blue for testing
        POKE(0xCC08 + j, test_colors[5][j]); // BG1 set to magenta for testing
    }                


    POKE(MMU_IO_CTRL, 0x00);  // IO PAGE 0
}
__attribute__((aligned(2)))
uint16_t memtext_text_memory[4800]; // 80x60 words
__attribute__((aligned(2)))
uint16_t memtext_color_memory[4800]; // 80x60 words

void memtext_clear(void) {

    for(uint16_t i = 0; i < 4800; i++) {
        memtext_text_memory[i] = 0x0020; // space char
        memtext_color_memory[i] = 0x0101; // color index 1 for both fg and bg
    }

}

void memtext_init_memory_pointers(void * text_mem_addr, void *color_mem_addr) {
    POKE(0xD304, (uint16_t) text_mem_addr & 0xFF); // text memory address low byte
    POKE(0xD305, ((uint16_t) text_mem_addr >> 8) & 0xFF);
    POKE(0xD306, 0x00);
    POKE(0xD308, (uint16_t) color_mem_addr & 0xFF); // color memory address low byte
    POKE(0xD309, ((uint16_t) color_mem_addr >> 8) & 0xFF);
    POKE(0xD30A, 0x00);    
}

void memtext_print_at(uint8_t x, uint8_t y, char * c, uint16_t color, uint8_t fg_lut_idx, uint8_t bg_lut_idx) {
    if (x >= 80 || y >= 60) {
        return; // out of bounds
    }
    for (uint8_t i = 0; i < strlen(c); i++) {
        if (x + i >= 80) {
            break; // stop if we reach end of line
        }
        // char value is bits 0-7, fg lut index is bit 10, bg lut index is bit 11
        // font bank is 0, bits 8 and 9 are 0
        uint16_t char_value = ((uint16_t)fg_lut_idx << 10) | ((uint16_t)bg_lut_idx << 11) | c[i];
        memtext_text_memory[y * 80 + x + i] = char_value;
        memtext_color_memory[y * 80 + x + i] = color;
    }
}

void memtext_enable(void) {
    POKE(VKY_MSTR_CTRL_0, 0x01);  // ENABLE TEXT MODE        
    POKE(VKY_MSTR_CTRL_1, 0x40);  // ENABLE MEMTEXT OVERRIDE BLOCK MODE    
    POKE(0xD300, 0x01);
}

void memtext_disable(void) {
    POKE(VKY_MSTR_CTRL_0, 0x01);  // ENABLE TEXT MODE    
    POKE(VKY_MSTR_CTRL_1, 0x00);  // DISABLE MEMTEXT OVERRIDE BLOCK MODE    
    POKE(0xD300, 0x00);
}
 

int main(int argc, char *argv[]) {
    (void) argc;
    (void) argv;

    input_handler_init();

    memtext_copy_font();
    memtext_set_color_lut();
    memtext_init_memory_pointers(memtext_text_memory, memtext_color_memory);
    memtext_clear();

    memtext_print_at(0, 0, "Memtext Test:  use the F and B keys to toggle between LUTs 0 and 1", text_color, 0, 0);
    memtext_print_at(0, 1, "Press X to Exit", text_color, 0, 0);
    memtext_print_at(0, 2, "FG LUT: ", text_color, 0, 0);
    memtext_print_at(7,2, fg_lut_idx == 0 ? "0 - White     " : "1 - Yellow     ", text_color, 0, 0);
    memtext_print_at(0, 3, "BG LUT: ", text_color, 0, 0);
    memtext_print_at(7,3, bg_lut_idx == 0 ? "0 - Blue     " : "1 - Magenta     ", text_color, 0, 0);
    memtext_print_at(0, 4, "Test Pattern: ", text_color, 0,0);
    memtext_print_at(14,4, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
    memtext_print_at(14,5, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
    memtext_print_at(14,6, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
    memtext_print_at(14,7, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
    memtext_print_at(14,8, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern

    memtext_enable();
    
    while (true) {
        input_handler_poll();
        InputState *input = input_state_data();
        if (input->edge.exit) {
            break;
        }
        if (input->edge.lut_changed) {
            // toggle between two sets of LUTs for foreground and background and print current LUT indices
            // clear one-shot edge triggers after processing
            memtext_print_at(0, 2, "FG LUT: ", text_color, 0, 0);
            memtext_print_at(7,2, fg_lut_idx == 0 ? "0 - White     " : "1 - Yellow     ", text_color, 0, 0);
            memtext_print_at(0, 3, "BG LUT: ", text_color, 0, 0);
            memtext_print_at(7,3, bg_lut_idx == 0 ? "0 - Blue     " : "1 - Magenta     ", text_color, 0, 0);

            memtext_print_at(0, 4, "Test Pattern: ", text_color,0,0); 
            memtext_print_at(14,4, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
            memtext_print_at(14,5, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
            memtext_print_at(14,6, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
            memtext_print_at(14,7, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
            memtext_print_at(14,8, "\x80\x80\x80\x80\x80", test_pattern_color, fg_lut_idx, bg_lut_idx); // char 128 is test pattern
        }

        input_state_clear_edges(input);        
    }
    
    memtext_disable();
    return 0;

}
