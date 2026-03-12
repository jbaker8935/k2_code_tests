#define F256LIB_IMPLEMENTATION
#include "f256lib.h"
#include <stdio.h>
#include <string.h>

#include "../src/fat32_stream.h"
#include "../src/timer.h"
#include "../src/input.h"
#include "../src/input_handler.h"

#define CHUNK2K 0x0800
#define CHUNK8K 0x2000
#define CHUNK256B 0x0100
#define CHUNK64B 0x40
#define MP3_FRAME_BYTES 2048  // cap bytes sent to FIFO per call
// VS1053b CTRL modes
#define CTRL_Start 0x01  // 1: start transfer, followed by 0 to stop
#define CTRL_RWn 0x02    // 1: read mode, 0: write mode
#define CTRL_Busy 0x80   // if set, spi transfer is busy

#define VS_SCI_CTRL 0xD700
// VS1053b CTRL modes
#define CTRL_Start 0x01  // 1: start transfer, followed by 0 to stop
#define CTRL_RWn 0x02    // 1: read mode, 0: write mode
#define CTRL_Busy 0x80   // if set, spi transfer is busy

#define VS_SCI_ADDR 0xD701
// VS1053b specific SCI addresses
#define VS_SCI_ADDR_MODE 0x00
#define VS_SCI_ADDR_STATUS 0x0001
#define VS_SCI_ADDR_BASS 0x0002
#define VS_SCI_ADDR_CLOCKF 0x0003
#define VS_SCI_ADDR_WRAM 0x0006
#define VS_SCI_ADDR_WRAMADDR 0x0007
#define VS_SCI_ADDR_HDAT0 0x0008
#define VS_SCI_ADDR_HDAT1 0x0009
#define VS_SCI_ADDR_VOL 0x000B

#define SM_RESET 0x0004  /* bit 2 */
#define SM_CANCEL 0x0008 /* bit 3 */

#define VS_SCI_DATA 0xD702    // 2 bytes
#define VS_FIFO_COUNT 0xD704  // 2 bytes
#define VS_FIFO_DATA 0xD707

#define SDI_MAX_TRANSFER_SIZE 32
#define PAR_END_FILL_BYTE 0x1e06 /* VS1063, VS1053 */
#define SDI_END_FILL_BYTES 2050  /* 2050 bytes of endFillByte */

char filename[256] = {0};
char base_filename[32] = {0};
char base_mp3filename[32] = {0};
char g_base_dir[256] = {0};

fat32_file_t mp3file;

uint16_t bufferIndex = 0;  // index for the local 8k buffer register
char buffer[CHUNK2K];      // 4x the size of the VS FIFO buffer
uint16_t bytesToTopOff = 0;
uint16_t bytes_read = 0;
uint32_t total_bytes_read = 0;
uint16_t mp3_frame_bytes = 0;
bool use_playlist = false;
bool playMP3 = false;
bool mp3Done = false;
bool anim_started = false;

uint16_t vs1053_read_sci(uint8_t addr) {
    POKE(VS_SCI_ADDR, addr);
    POKE(VS_SCI_CTRL, CTRL_Start | CTRL_RWn);  // Activate xCS and start read
    POKE(VS_SCI_CTRL, 0);                      // Deactivate xCS

    while (PEEK(0xD700) & CTRL_Busy)
        ;

    uint16_t ret = ((uint16_t)PEEK(0xD703) << 8) | PEEK(0xD702);
    return ret;
}

void vs1053_write_sci(uint8_t addr, uint16_t data) {

    POKE(VS_SCI_ADDR, addr);
    POKEW(VS_SCI_DATA, data);
    POKE(VS_SCI_CTRL, CTRL_Start);  // start write
    POKE(VS_SCI_CTRL, 0);           // deactivate
    while (PEEK(0xD700) & CTRL_Busy)
        ;
    return;
}

static inline void vs1053_write_mem(uint16_t wram_addr, uint16_t data) {
    vs1053_write_sci(VS_SCI_ADDR_WRAM, wram_addr);
    vs1053_write_sci(VS_SCI_ADDR_WRAM, data);
}
// make inline after debugging
uint16_t vs1053_read_mem(uint16_t wram_addr) {
    vs1053_write_sci(VS_SCI_ADDR_WRAM, wram_addr);
    return vs1053_read_sci(VS_SCI_ADDR_WRAM);
}

int16_t VS1053bStreamBufferFillWords(void) {
    volatile uint16_t wrp, rdp;
    volatile int16_t res;
    int16_t bufSize = 0x400;
    vs1053_write_sci(VS_SCI_ADDR_WRAMADDR, 0x5A7D);
    wrp = vs1053_read_sci(VS_SCI_ADDR_WRAM);
    rdp = vs1053_read_sci(VS_SCI_ADDR_WRAM);
    res = wrp - rdp;
    if (res < 0) {
        return res + bufSize;
    }
    return res;
}

int16_t VS1053bStreamBufferFreeWords(void) {
    volatile int16_t bufSize = 0x400;
    volatile int16_t res = bufSize - VS1053bStreamBufferFillWords();
    if (res < 2) {
        return 0;
    }
    return res - 2;
}

int16_t VS1053bAudioBufferFillWords(void) {
    int16_t wrp, rdp;
    vs1053_write_sci(VS_SCI_ADDR_WRAMADDR, 0x5A80);
    wrp = vs1053_read_sci(VS_SCI_ADDR_WRAM);
    rdp = vs1053_read_sci(VS_SCI_ADDR_WRAM);
    return (wrp - rdp) & 4095;
}

int16_t VS1053bAudioBufferFreeWords(void) {
    int16_t res = 4096 - VS1053bAudioBufferFillWords();
    if (res < 2) {
        return 0;
    }
    return res - 2;
}

// codec enable all lines
void openAllCODEC() {
    POKE(0xD620, 0x1F);
    POKE(0xD621, 0x2A);
    POKE(0xD622, 0x01);
    while (PEEK(0xD622) & 0x01)
        ;

    // Set volume to a reasonable level

    POKE(0xD620, 0x68);
    POKE(0xD621, 0x05);
    POKE(0xD622, 0x01);
    while (PEEK(0xD622) & 0x01)
        ;

}


void boostVSClock() {
    // target the clock register
    POKEW(VS_SCI_ADDR, VS_SCI_ADDR_CLOCKF);
    // 4.5X clock multiplier, no frills
    POKEW(VS_SCI_DATA, 0xC000);
    // trigger the command
    POKE(VS_SCI_CTRL, CTRL_Start);
    POKE(VS_SCI_CTRL, 0);
    // check to see if it's done
    while (PEEK(VS_SCI_CTRL) & CTRL_Busy)
        ;
}
__attribute__((noinline, optnone)) void flush_mp3buffer() {
    uint8_t endFillByte = vs1053_read_mem(PAR_END_FILL_BYTE);
    uint16_t rawFIFOCount = PEEKW(VS_FIFO_COUNT);
    uint16_t bytesToTopOff = 2048 - (rawFIFOCount & 0x0FFF);  // found how many bytes are left in the 2KB buffer

    uint16_t sound_size = SDI_END_FILL_BYTES;

    while (sound_size > 0) {
        for (uint8_t i = 0; i < bytesToTopOff && sound_size > 0; i++) {
            POKE(VS_FIFO_DATA, endFillByte);
            sound_size--;
        }
        // wait for some space
        do {
            rawFIFOCount = PEEKW(VS_FIFO_COUNT);
        } while ((rawFIFOCount & 0x0FFF) > 1792);
        bytesToTopOff = 2048 - (rawFIFOCount & 0x0FFF);  // found how many fill bytes left
    }
}

__attribute__((noinline)) uint16_t mp3_stream_reader() {
    // uint8_t bytes_read = 0;  // local 8 bit def
    uint16_t rawFIFOCount = 0;
    uint16_t streamBufferFillWords = 0;

    streamBufferFillWords = VS1053bStreamBufferFillWords();

    while (!mp3Done) {
        // This implementation is writing to the FPGA fifo in 512 byte chunks.
        // if check_stream_buffer is true the function will yield early if the VS1053b stream buffer 
        // has less than 256 words available.
        // The FPGA should be handling that check and provide backpressure by not consuming from the fifo 
        // when the stream buffer is full

        // For testing I have a toggle which enables and disables the stream buffer check.

        //
        // yield for input polling
        if(mp3_frame_bytes >= MP3_FRAME_BYTES) {
            mp3_frame_bytes = 0;
            return streamBufferFillWords; 
        }

        if (check_stream_buffer && streamBufferFillWords >= 768) {
            return streamBufferFillWords;  // not enough space in stream buffer, wait for next call
        }

        rawFIFOCount = PEEKW(VS_FIFO_COUNT);
        rawFIFOCount &= 0x0FFF;  // mask to 12 bits
        // check FPGA fifo capacity
        if (rawFIFOCount > 2048 - 512) {
            return streamBufferFillWords;  // skip, enough data in FIFO
        }

        bytes_read = fat32_read(&mp3file, (uint8_t *)buffer, 512);

        if (fat32_error(&mp3file)) {
            // Error reading MP3 data
            fat32_close(&mp3file);
            textReset();
            textGotoXY(0, 10);
            textPrint("Error reading MP3 data");
            getchar();
            mp3Done = true;
            total_bytes_read = 0;   // clear state so next file starts fresh
            return streamBufferFillWords;
        }

        for (uint16_t i = 0; i < bytes_read; i++) {
            POKE(VS_FIFO_DATA, buffer[i]);
        }

        mp3_frame_bytes += bytes_read;
        total_bytes_read += bytes_read;
        if (total_bytes_read == mp3file.file_size) {
            mp3Done = true;
            fat32_close(&mp3file);
            flush_mp3buffer();
            total_bytes_read = 0;     // reset counter now that file is closed
        }

        streamBufferFillWords = VS1053bStreamBufferFillWords();
    }
}


int main(int argc, char *argv[]) {
    // set global base path
    char *last_slash = strrchr(argv[0], '/');
    if (last_slash != NULL) {
        uint8_t dir_len = last_slash - argv[0] + 1;
        strncpy(g_base_dir, argv[0], dir_len);
        g_base_dir[dir_len] = '\0';
    }

    // init fast sd stream reading
    if (!fat32_init()) {
        printf("FAILED: FAT32 initialization failed\n");
        getchar();
        return -1;
    }
 
    strcpy(filename, g_base_dir);
    strcat(filename, "ba.mp3");
    if (!fat32_open(&mp3file, filename)) {
        textReset();
        textGotoXY(0, 0);
        printf("No ba.mp3 found in base dir\n");
        printf("key to exit\n");
        getchar();
        return -1;
    }

    openAllCODEC();
    boostVSClock();

    input_handler_init();

    textGotoXY(0, 0);
    textPrint("Playing ba.mp3, press X to exit, S to toggle stream buffer check");

    textGotoXY(0, 2);
    textPrint("Stream buffer check is currently ON. Toggle with S key.");
     
    while (true) {
        input_handler_poll();
        InputState *input = input_state_data();
        uint16_t streamFill=0;
        if (input->edge.exit) {
            break;
        }

        if (input->edge.toggled_stream_buffer_check) {
            textGotoXY(0, 2);
            if (check_stream_buffer) {
                textPrint("Stream buffer check is currently ON. Toggle with S key. ");
            } else {
                textPrint("Stream buffer check is currently OFF. Toggle with S key.");
            }
        }

        streamFill = mp3_stream_reader();

        // use textPrint to display a simple bar graph of the stream buffer fill level for debugging
        textGotoXY(0, 4);
        textPrint("Stream buffer fill: ");
        uint8_t ticks = mathUnsignedDivision(streamFill, 64);  // each tick represents 64 words in the stream buffer
        for (uint8_t i = 0; i < 16; i++) {
            if (i < ticks) {
                textPrint("#");
            } else {
                textPrint(" ");
            }
        }


        input_state_clear_edges(input);        
    }
    
    return 0;

}
