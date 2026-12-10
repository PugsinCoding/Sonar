#ifndef SONAR_H
#define SONAR_H

#include "timerISR.h"

// Triggers HC-SR04 on PC0 (Trig) and measures Echo on PB0 in centimeters.
// Returns distance in cm (2..100), or 255 if no object is within range / timed out.
uint8_t sonarRead() {
    uint16_t timeout = 0;
    uint16_t pulse_us = 0;

    // 1. Send a clean 10 us HIGH pulse on Trig (PC0)
    PORTC &= ~(1 << PC0);
    _delay_us(2);
    PORTC |= (1 << PC0);
    _delay_us(10);
    PORTC &= ~(1 << PC0);

    // 2. Wait for Echo (PB0) to go HIGH (max ~2 ms timeout so it never hangs)
    while (!(PINB & (1 << PB0))) {
        _delay_us(1);
        if (++timeout > 2000) {
            return 255; // Sensor disconnected or missed echo
        }
    }

    // 3. Measure how long Echo (PB0) stays HIGH in microseconds
    // Cap at 6,000 us (~100 cm max range) so a single read never takes > 6 ms
    while (PINB & (1 << PB0)) {
        _delay_us(1);
        pulse_us++;
        if (pulse_us > 6000) {
            return 255; // Out of range (> 100 cm)
        }
    }

    // 4. Convert microseconds to centimeters (speed of sound: ~58 us per cm round-trip)
    // Add a small loop-overhead correction (~1.15x) since each loop iteration takes ~1.15 us at 16 MHz
    uint8_t distance_cm = (uint8_t)((pulse_us * 115UL) / (100UL * 58UL));
    return distance_cm;
}


#endif