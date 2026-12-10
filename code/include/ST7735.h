#ifndef ST7735_H
#define ST7735_H

#include "spiAVR.h"
#include <math.h>

#define ORIGIN_X 127
#define ORIGIN_Y 64
#define MAX_RADIUS 63
#define DEG_TO_RAD 0.01745329f
#define X_OFFSET 0   // Change to 2 if you see a sliver of static on the side
#define Y_OFFSET 16   // Change to 3 if you see a sliver of static on top/bottom
#define R_MINI  0x15  // 21 pixels
#define R_MED   0x4B  // 75 pixels
#define R_LARGE 0x7E  // 126 pixels

void HardwareReset(){
    PORTD &= ~(1 << PD7);           // Start RST HIGH (not in reset)
    _delay_ms(200);                    // Delays for 200ms
    PORTD |= (1 << PD7);            // Sets RST LOW
    _delay_ms(200);                    // Delays for 200ms
}

// Helper functions to keep your state machine clean
void Send_Command(uint8_t cmd) {
    PORTB &= ~(1 << PB1); // CS Low (select LCD)
    PORTB &= ~(1 << PB2);    // A0 Low (Command mode)
    SPI_SEND(cmd);
    PORTB |= (1 << PB1);  // CS High (deselect LCD)
}

void Send_Data(uint8_t data) {
    PORTB &= ~(1 << PB1); // CS Low
    PORTB |= (1 << PB2);     // A0 High (Data mode)
    SPI_SEND(data);
    PORTB |= (1 << PB1);  // CS High
}

void Hardware_Init_LCD() {
    HardwareReset();
    Send_Command(0x01); // SWReset FIRST
    _delay_ms(150);
    Send_Command(0x11); // SLPOUT SECOND
    _delay_ms(200);
    Send_Command(0x36); // MADCTL AFTER reset!
    Send_Data(0xC8);
    Send_Command(0x3A); // COLMOD
    Send_Data(0x05);    // 16-bit color mode
    _delay_ms(10);
    Send_Command(0x29); // DISPON
    _delay_ms(200);
}


void Set_Address_Window(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    // Column Address Set (X)
    Send_Command(0x2A); // CASET
    Send_Data(0x00);
    Send_Data(x0 + X_OFFSET);
    Send_Data(0x00);
    Send_Data(x1 + X_OFFSET);

    // Row Address Set (Y)
    Send_Command(0x2B); // RASET
    Send_Data(0x00);
    Send_Data(y0 + Y_OFFSET);
    Send_Data(0x00);
    Send_Data(y1 + Y_OFFSET);

    // Prep RAM for pixel data
    Send_Command(0x2C); // RAMWR
}

// Fast full-screen fill using your new window function
void Fill_Screen(uint16_t color) {
    Set_Address_Window(0, 0, 127, 127);

    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    PORTB &= ~(1 << PB1); // CS Low
    PORTB |= (1 << PB2);     // Data mode
    for (uint16_t i = 0; i < 128 * 128; i++) {
        SPI_SEND(hi);
        SPI_SEND(lo);
    }
    PORTB |= (1 << PB1);  // CS High
}

void Fill_Address_Box(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint16_t color){
    Set_Address_Window(x0, y0, x1, y1);

    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    PORTB &= ~(1 << PB1); // CS Low
    PORTB |= (1 << PB2);     // Data mode
    for (uint16_t i = 0; i < 128 * 128; i++) {
        SPI_SEND(hi);
        SPI_SEND(lo);
    }
    PORTB |= (1 << PB1);  // CS High
}

// Single pixel helper for sonar lines, arcs, and blips!
void Draw_Pixel(uint8_t x, uint8_t y, uint16_t color) {
    if (x >= 128 || y >= 128) return; // Prevent drawing out of bounds

    Set_Address_Window(x, y, x, y);

    PORTB &= ~(1 << PB1); // CS Low
    PORTB |= (1 << PB2);     // Data mode
    SPI_SEND(color >> 8);
    SPI_SEND(color & 0xFF);
    PORTB |= (1 << PB1);  // CS High
}

void Draw_Polar_Line(uint8_t angle_deg, uint8_t length, uint16_t color) {
    float rad = angle_deg * DEG_TO_RAD;
    float cos_a = cosf(rad);
    float sin_a = sinf(rad);

    for (uint8_t r = 0; r <= length; r++) {
        // When erasing (color == 0x0000), skip the 3 arc radii so your arcs stay intact!
        if (color == 0x0000 && (r == R_MINI || r == R_MED || r == R_LARGE)) {
            continue;
        }

        int16_t x = ORIGIN_X - (int16_t)(r * sin_a + 0.5f);
        int16_t y = ORIGIN_Y - (int16_t)(r * cos_a + 0.5f);

        if (x >= 0 && x < 128 && y >= 0 && y < 128) {
            Draw_Pixel((uint8_t)x, (uint8_t)y, color);
        }
    }
}

void Draw_Arcs(uint16_t color){
    
    //for R_MINI
    for(uint8_t angle_deg = 0; angle_deg <= 180; angle_deg++){
        float rad = angle_deg * DEG_TO_RAD;
        float cos_a = cosf(rad);
        float sin_a = sinf(rad);
        int16_t x = ORIGIN_X - (int16_t)(R_MINI * sin_a + 0.5f); // Minus flips it to point LEFT!
        int16_t y = ORIGIN_Y - (int16_t)(R_MINI * cos_a + 0.5f);
        Draw_Pixel((uint8_t)x, (uint8_t)y, color);
    }

    //for R_MED
    for(uint8_t angle_deg = 0; angle_deg <= 180; angle_deg++){
        float rad = angle_deg * DEG_TO_RAD;
        float cos_a = cosf(rad);
        float sin_a = sinf(rad);
        int16_t x = ORIGIN_X - (int16_t)(R_MED * sin_a + 0.5f); // Minus flips it to point LEFT!
        int16_t y = ORIGIN_Y - (int16_t)(R_MED * cos_a + 0.5f);
        Draw_Pixel((uint8_t)x, (uint8_t)y, color);
    }

    //for R_LARGE
    for(uint8_t angle_deg = 0; angle_deg <= 180; angle_deg++){
        float rad = angle_deg * DEG_TO_RAD;
        float cos_a = cosf(rad);
        float sin_a = sinf(rad);
        int16_t x = ORIGIN_X - (int16_t)(R_LARGE * sin_a + 0.5f); // Minus flips it to point LEFT!
        int16_t y = ORIGIN_Y - (int16_t)(R_LARGE * cos_a + 0.5f);
        Draw_Pixel((uint8_t)x, (uint8_t)y, color);
    }
}

#endif /* ST7735_H */