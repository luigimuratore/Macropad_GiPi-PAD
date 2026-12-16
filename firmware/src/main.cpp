#include <Arduino.h>
#include <Wire.h>
#include <HID.h>
#include <avr/pgmspace.h>

// Pro Micro standard: rows D4-D7, columns D8-D10/D16; diode band toward rows.
static const uint8_t rows[] = {4, 5, 6, 7};
static const uint8_t cols[] = {8, 9, 10, 16};
static const uint8_t encA[] = {0, 14}, encB[] = {1, 15}, encSW[] = {A1, A2};
static const uint8_t LED_PIN = A3, SLIDER = A0;
static const uint8_t OLED_ADDR = 0x3c;

// Keyboard (report 1) and consumer control (report 2). HID usages, not ASCII.
static const uint8_t reportDescriptor[] PROGMEM = {
  0x05,0x01,0x09,0x06,0xA1,0x01,0x85,0x01,0x05,0x07,0x19,0xE0,0x29,0xE7,
  0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x08,0x81,0x02,0x95,0x01,0x75,0x08,
  0x81,0x01,0x95,0x06,0x75,0x08,0x15,0x00,0x25,0x73,0x05,0x07,0x19,0x00,
  0x29,0x73,0x81,0x00,0xC0,
  0x05,0x0C,0x09,0x01,0xA1,0x01,0x85,0x02,0x15,0x00,0x26,0xFF,0x03,
  0x19,0x00,0x2A,0xFF,0x03,0x75,0x10,0x95,0x01,0x81,0x00,0xC0
};
struct KeyReport { uint8_t modifiers, reserved, keys[6]; };
static KeyReport keyboard = {};
static uint8_t layer = 0, previousEncoder[2], previousButtons = 0;
static uint16_t stableKeys = 0, candidateKeys = 0;
static uint32_t candidateAt = 0, lastOled = 0, lastSlider = 0;
static int sliderLast = -1;
static int8_t encoderAccum[2] = {};
static uint32_t lastButtonEvent[2] = {};
// Key 1 changes profile. Remaining keys send F1-F15, shifted by profile.
static const uint8_t keycodes[15] PROGMEM = {0x3a,0x3b,0x3c,0x3d,0x3e,0x3f,0x40,0x41,0x42,0x43,0x44,0x45,0x68,0x69,0x6a};

static void sendKeyboard() { HID().SendReport(1, &keyboard, sizeof(keyboard)); }
static void consumer(uint16_t usage) { HID().SendReport(2, &usage, 2); usage = 0; HID().SendReport(2, &usage, 2); }
static void scanKeys() {
  uint16_t sample = 0;
  for (uint8_t r=0; r<4; ++r) {
    pinMode(rows[r], OUTPUT); digitalWrite(rows[r], LOW); delayMicroseconds(30);
    for (uint8_t c=0; c<4; ++c) if (!digitalRead(cols[c])) sample |= (uint16_t)1 << (r*4+c);
    pinMode(rows[r], INPUT);
  }
  uint32_t now = millis();
  if (sample != candidateKeys) { candidateKeys = sample; candidateAt = now; }
  if (sample == stableKeys || now - candidateAt < 8) return;
  uint16_t pressed = sample & ~stableKeys;
  stableKeys = sample;
  if (pressed & 1) { layer = (layer + 1) % 4; lastOled = 0; }
  keyboard = {};
  keyboard.modifiers = layer == 0 ? 0 : layer == 1 ? 0x01 : layer == 2 ? 0x02 : 0x04;
  uint8_t count=0;
  for (uint8_t i=1; i<16 && count<6; ++i) if (sample & ((uint16_t)1 << i)) keyboard.keys[count++] = pgm_read_byte(&keycodes[i-1]);
  if (!count) keyboard.modifiers = 0;
  sendKeyboard();
}
static void scanEncoders() {
  // Valid Gray-code transitions; one action per four transitions.
  static const int8_t transition[] PROGMEM = {0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
  for (uint8_t i=0; i<2; ++i) {
    uint8_t state = (digitalRead(encA[i]) << 1) | digitalRead(encB[i]);
    encoderAccum[i] += (int8_t)pgm_read_byte(&transition[(previousEncoder[i]<<2)|state]);
    previousEncoder[i] = state;
    if (encoderAccum[i] >= 4) { consumer(0x00e9); encoderAccum[i]=0; }
    if (encoderAccum[i] <= -4) { consumer(0x00ea); encoderAccum[i]=0; }
    uint8_t mask = 1 << i;
    bool down = !digitalRead(encSW[i]);
    if (down && !(previousButtons & mask) && millis()-lastButtonEvent[i] > 50) { consumer(i ? 0x00cd : 0x00e2); lastButtonEvent[i]=millis(); } // play/pause, mute
    if (down) previousButtons |= mask; else previousButtons &= ~mask;
  }
}
// SSD1306: page updates are streamed in 16-byte pieces; no 1024-byte framebuffer.
static void oledCommand(uint8_t value) { Wire.beginTransmission(OLED_ADDR); Wire.write(0x00); Wire.write(value); Wire.endTransmission(); }
static void oledInit() {
  const uint8_t cmds[] PROGMEM = {0xae,0xd5,0x80,0xa8,0x3f,0xd3,0x00,0x40,0x8d,0x14,0x20,0x02,0xa1,0xc8,0xda,0x12,0x81,0x7f,0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0xaf};
  for (uint8_t i=0; i<sizeof(cmds); ++i) oledCommand(pgm_read_byte(&cmds[i]));
}
static void oledDraw() {
  static uint8_t page = 0;
  {
    oledCommand(0xb0 | page); oledCommand(0x00); oledCommand(0x10);
    for (uint8_t chunk=0; chunk<8; ++chunk) {
      Wire.beginTransmission(OLED_ADDR); Wire.write(0x40);
      for (uint8_t j=0; j<16; ++j) {
        uint8_t x = chunk*16+j, b=0;
        // Four profile blocks; active profile is filled. Slider bar below.
        if (page >= 1 && page <= 2 && x >= 8 && x < 88) {
          uint8_t n=(x-8)/20, local=(x-8)%20;
          if (local < 16) b = n == layer ? 0xff : (page == 1 ? 0x01 : 0x80) | (local == 0 || local == 15 ? 0xff : 0);
        }
        if (page == 5 && x >= 8 && x < 120) {
          uint8_t v = sliderLast < 0 ? 0 : (uint32_t)sliderLast*110/1023;
          b = x == 8 || x == 119 ? 0xff : (x-9 < v ? 0x7e : 0x42);
        }
        Wire.write(b);
      }
      Wire.endTransmission();
    }
  }
  page = (page+1) % 8;
}
void setup() {
  static HIDSubDescriptor node(reportDescriptor, sizeof(reportDescriptor)); HID().AppendDescriptor(&node);
  for (uint8_t i=0;i<4;++i) { pinMode(rows[i],INPUT); pinMode(cols[i],INPUT_PULLUP); }
  for (uint8_t i=0;i<2;++i) { pinMode(encA[i],INPUT_PULLUP); pinMode(encB[i],INPUT_PULLUP); pinMode(encSW[i],INPUT_PULLUP); previousEncoder[i]=(digitalRead(encA[i])<<1)|digitalRead(encB[i]); }
  pinMode(LED_PIN, OUTPUT); digitalWrite(LED_PIN, HIGH);
  Wire.begin(); Wire.setClock(400000); oledInit();
}
void loop() {
  scanKeys(); scanEncoders();
  uint32_t now=millis();
  if (now-lastSlider >= 30) { lastSlider=now; int reading=analogRead(SLIDER); if (sliderLast<0 || abs(reading-sliderLast)>=8) sliderLast=reading; }
  if (now-lastOled >= 30) { lastOled=now; oledDraw(); }
}
