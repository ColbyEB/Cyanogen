#include <avr/pgmspace.h>

// 256-sample sine wave lookup table (8-bit, 0-255)
const uint8_t sineTable[256] PROGMEM = {
  128,131,134,137,140,143,146,149,152,155,158,162,165,167,170,173,
  176,179,182,185,188,191,194,196,199,202,204,207,209,212,214,217,
  219,221,224,226,228,230,232,234,236,238,239,241,243,244,246,247,
  248,249,250,251,252,253,253,254,254,254,255,255,255,255,255,255,
  255,255,255,255,255,255,254,254,254,253,253,252,251,250,249,248,
  247,246,244,243,241,239,238,236,234,232,230,228,226,224,221,219,
  217,214,212,209,207,204,202,199,196,194,191,188,185,182,179,176,
  173,170,167,165,162,158,155,152,149,146,143,140,137,134,131,128,
  124,121,118,115,112,109,106,103,100, 97, 94, 90, 87, 85, 82, 79,
   76, 73, 70, 67, 64, 61, 58, 56, 53, 50, 48, 45, 43, 40, 38, 35,
   33, 31, 28, 26, 24, 22, 20, 18, 16, 14, 13, 11,  9,  8,  6,  5,
    4,  3,  2,  1,  1,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  1,  1,  2,  3,  4,  5,  6,  8,  9, 11,
   13, 14, 16, 18, 20, 22, 24, 26, 28, 31, 33, 35, 38, 40, 43, 45,
   48, 50, 53, 56, 58, 61, 64, 67, 70, 73, 76, 79, 82, 85, 87, 90,
   94, 97,100,103,106,109,112,115,118,121,124,127
};

uint8_t index = 0;

void setup() {
  // Set pin 9 as output (OC1A - Timer1)
  pinMode(9, OUTPUT);

  // Configure Timer1 for fast PWM, 8-bit, no prescaler
  // This gives PWM frequency = 16MHz / 256 = 62.5 kHz
  TCCR1A = _BV(COM1A1) | _BV(WGM10);   // Fast PWM 8-bit, non-inverting on OC1A
  TCCR1B = _BV(WGM12)  | _BV(CS10);    // Fast PWM, no prescaler

  // Configure Timer2 to trigger an interrupt at the desired sample rate
  // Sample rate = 16MHz / (prescaler * (OCR2A+1))
  // For ~400Hz sine wave: sample rate = 400Hz * 256 samples = 102,400 Hz
  // 16,000,000 / (8 * 20) = 100,000 Hz → close enough
  TCCR2A = _BV(WGM21);                  // CTC mode
  TCCR2B = _BV(CS21);                   // Prescaler = 8
  OCR2A  = 19;                           // 16M / (8 * 20) = 100kHz sample rate
  TIMSK2 = _BV(OCIE2A);                 // Enable Timer2 compare interrupt

  sei(); // Enable global interrupts
}

// Timer2 ISR - outputs next sine sample
ISR(TIMER2_COMPA_vect) {
  OCR1AL = pgm_read_byte(&sineTable[index++]); // index wraps at 256 automatically
}

void loop() {
  // Nothing here - everything is interrupt-driven
}