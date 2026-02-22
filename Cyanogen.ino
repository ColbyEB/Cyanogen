#include <avr/pgmspace.h>
#include <avr/io.h>

// ─── Sine table ───────────────────────────────────────────────────────────────
const uint8_t sineTable[256] PROGMEM = {
    128, 131, 134, 137, 140, 143, 146, 149, 152, 155, 158, 162, 165, 167, 170, 173,
    176, 179, 182, 185, 188, 191, 194, 196, 199, 202, 204, 207, 209, 212, 214, 217,
    219, 221, 224, 226, 228, 230, 232, 234, 236, 238, 239, 241, 243, 244, 246, 247,
    248, 249, 250, 251, 252, 253, 253, 254, 254, 254, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 254, 254, 254, 253, 253, 252, 251, 250, 249, 248,
    247, 246, 244, 243, 241, 239, 238, 236, 234, 232, 230, 228, 226, 224, 221, 219,
    217, 214, 212, 209, 207, 204, 202, 199, 196, 194, 191, 188, 185, 182, 179, 176,
    173, 170, 167, 165, 162, 158, 155, 152, 149, 146, 143, 140, 137, 134, 131, 128,
    124, 121, 118, 115, 112, 109, 106, 103, 100, 97, 94, 90, 87, 85, 82, 79,
    76, 73, 70, 67, 64, 61, 58, 56, 53, 50, 48, 45, 43, 40, 38, 35,
    33, 31, 28, 26, 24, 22, 20, 18, 16, 14, 13, 11, 9, 8, 6, 5,
    4, 3, 2, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 4, 5, 6, 8, 9, 11,
    13, 14, 16, 18, 20, 22, 24, 26, 28, 31, 33, 35, 38, 40, 43, 45,
    48, 50, 53, 56, 58, 61, 64, 67, 70, 73, 76, 79, 82, 85, 87, 90,
    94, 97, 100, 103, 106, 109, 112, 115, 118, 121, 124, 127};

const uint8_t triTable[256] PROGMEM = {
    128, 130, 132, 134, 136, 138, 140, 142, 144, 146, 148, 150, 152, 154, 156, 158,
    160, 162, 164, 166, 168, 170, 172, 174, 176, 178, 180, 182, 184, 186, 188, 190,
    192, 194, 196, 198, 200, 202, 204, 206, 208, 210, 212, 214, 216, 218, 220, 222,
    224, 226, 228, 230, 232, 234, 236, 238, 240, 242, 244, 246, 248, 250, 252, 254,
    255, 253, 251, 249, 247, 245, 243, 241, 239, 237, 235, 233, 231, 229, 227, 225,
    223, 221, 219, 217, 215, 213, 211, 209, 207, 205, 203, 201, 199, 197, 195, 193,
    191, 189, 187, 185, 183, 181, 179, 177, 175, 173, 171, 169, 167, 165, 163, 161,
    159, 157, 155, 153, 151, 149, 147, 145, 143, 141, 139, 137, 135, 133, 131, 129,
    127, 125, 123, 121, 119, 117, 115, 113, 111, 109, 107, 105, 103, 101, 99, 97,
    95, 93, 91, 89, 87, 85, 83, 81, 79, 77, 75, 73, 71, 69, 67, 65,
    63, 61, 59, 57, 55, 53, 51, 49, 47, 45, 43, 41, 39, 37, 35, 33,
    31, 29, 27, 25, 23, 21, 19, 17, 15, 13, 11, 9, 7, 5, 3, 1,
    0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30,
    32, 34, 36, 38, 40, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62,
    64, 66, 68, 70, 72, 74, 76, 78, 80, 82, 84, 86, 88, 90, 92, 94,
    96, 98, 100, 102, 104, 106, 108, 110, 112, 114, 116, 118, 120, 122, 124, 126};

// ─── Sample rate ──────────────────────────────────────────────────────────────
// Timer1 fast PWM runs at 16MHz/256 = 62500 Hz
// We output one sample every 4 PWM cycles = 15625 Hz sample rate
// This gives plenty of headroom above the highest note (B4 = 493.88 Hz)
#define SAMPLE_RATE 15625.0f
#define SAMPLE_TICKS 4  // OCR1A wraps every 256 ticks; we wait 4 wraps
#define SCALE_DIVISOR 5 // divide mixed sum: max 8 voices * 255 / 5 = ~408, clamped

// ─── C Major scale from middle C (C4) ─────────────────────────────────────────
// Frequencies (Hz): C4, D4, E4, F4, G4, A4, B4, C5
// DDS step = round(freq * 65536 / SAMPLE_RATE)
struct Voice
{
  bool active;
  uint16_t step;
  uint16_t phase;
};

boolean left_hand = false;

Voice voices[10] = {
    {false, (uint16_t)(261.63f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // C4
    {false, (uint16_t)(293.66f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // D4
    {false, (uint16_t)(329.63f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // E4
    {false, (uint16_t)(349.23f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // F4
    {false, (uint16_t)(392.00f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // G4
    {false, (uint16_t)(440.00f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // A4
    {false, (uint16_t)(493.88f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // B4
    {false, (uint16_t)(523.25f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // C5
    {false, (uint16_t)(587.33f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // D5
    {false, (uint16_t)(659.25f * 65536.0f / SAMPLE_RATE + 0.5f), 0}, // E5
};

// ════════════════════════════════════════════════════════════════════════════════
//  *** EDIT THESE to turn notes on/off ***
// ════════════════════════════════════════════════════════════════════════════════
void configureNotes()
{
  voices[0].active = false; // C4
  voices[1].active = false; // D4
  voices[2].active = false; // E4
  voices[3].active = false; // F4
  voices[4].active = false; // G4
  voices[5].active = false; // A4
  voices[6].active = false; // B4
  voices[7].active = false; // C5
  voices[8].active = false; // D5
  voices[9].active = false; // E5
}
// ════════════════════════════════════════════════════════════════════════════════

// ─── Mix one sample from all active voices ────────────────────────────────────
inline uint8_t mixSample()
{
  int16_t sum = 0;
  uint8_t count = 0;

  for (uint8_t i = 0; i < 10; i++)
  {
    if (voices[i].active)
    {
      voices[i].phase += voices[i].step;
      sum += pgm_read_byte(&sineTable[voices[i].phase >> 8]);
      count++;
    }
  }

  if (count == 0)
    return 128; // silence (midpoint)

  // Divide by count to normalise volume regardless of how many voices are on
  return (uint8_t)(sum / count);
}

// ─── Setup ────────────────────────────────────────────────────────────────────
void setup()
{

  configureNotes();
  setupADCInterrupt();
  sei();
  // Pin 9 = OC1A output
  pinMode(9, OUTPUT);

  // Timer1: Fast PWM with ICR1 as TOP = 127 (7-bit)
  // PWM freq = 16MHz / 128 = 125 kHz
  ICR1 = 255;
  TCCR1A = _BV(COM1A1) | _BV(WGM11);            // Fast PWM TOP=ICR1, non-inverting
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS10); // Fast PWM, no prescaler
  OCR1A = 128;                                  // start at midpoint (silence)
}

volatile bool debounce_target[10] = {false};
volatile uint8_t debounce_count[10] = {0};
volatile bool voice_active[10] = {false};
volatile uint8_t adc_channel = 0;

#define DEBOUNCE_THRESHOLD 5

void setupADCInterrupt()
{
  ADMUX = _BV(REFS0);                            // AVcc reference, channel 0
  ADCSRA = _BV(ADEN) |                           // Enable ADC
           _BV(ADIE) |                           // Enable interrupt
           _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0); // Prescaler 128 (~9.6kHz)
  ADCSRA |= _BV(ADSC);                           // Start first conversion
}

ISR(ADC_vect)
{
  uint16_t result = ADC;
  uint8_t i = adc_channel;

  // Only process channels 0-4 (the 5 voice inputs)
  if (i < 5)
  {

    uint8_t voice_idx = left_hand ? i : i + 5;
    bool reading = result < 375;

    if (reading == debounce_target[voice_idx])
    {
      if (++debounce_count[voice_idx] >= DEBOUNCE_THRESHOLD)
      {
        voice_active[voice_idx] = reading;
        debounce_count[voice_idx] = 0;
      }
    }
    else
    {
      debounce_target[voice_idx] = reading;
      debounce_count[voice_idx] = 1;
    }
  }

  // Advance to next channel (cycle 0-4)
  adc_channel = (adc_channel + 1) % 5;
  ADMUX = _BV(REFS0) | adc_channel; // Select next channel
  ADCSRA |= _BV(ADSC);              // Start next conversion
}

// Call this in your main loop to sync voice_active into voices[]
void applyVoiceStates()
{
  for (uint8_t i = 0; i < 10; i++)
  {
    voices[i].active = voice_active[i];
  }
}

// ─── Main loop — busy-wait on Timer1 overflow ─────────────────────────────────
void loop()
{
  // Wait for SAMPLE_TICKS Timer1 overflows to pace our sample rate
  // Timer1 overflows at 62500 Hz; we trigger every 4 = 15625 Hz sample rate
  for (uint8_t tick = 0; tick < SAMPLE_TICKS; tick++)
  {
    // Wait for TOV1 (Timer1 overflow flag) to be set
    while (!(TIFR1 & _BV(TOV1)))
      ;
    TIFR1 = _BV(TOV1); // clear by writing 1
  }
  applyVoiceStates();

  OCR1A = mixSample();

  static uint32_t lastPrint = 0;
}
