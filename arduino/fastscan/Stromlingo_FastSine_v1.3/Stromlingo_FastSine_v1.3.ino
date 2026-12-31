/*
 * Stromlingo_FastSine_v1.3.ino
 * High-speed sinusoidal-scan firmware for Strømlinet / Strømlingo DIY AFM
 * Board: Arduino Nano (ATmega328P, 16 MHz, CH340/CH341 USB-Serial)
 *
 * Key features:
 *  - Pure sinusoidal X trajectory (linear X pixel positions, non-uniform arccos dwell times
 *    from PROGMEM, matching Streamlined_AFM_Controller_v4).
 *  - Trace-only image acquisition (forward half sampled; retrace half smoothly returns X to 0
 *    while the previous trace line transmits in the background via UART UDRE interrupt).
 *  - 1,000,000 baud (0.0% error on 16 MHz AVR with U2X0=1), compact 10-bit packed binary framing
 *    (4 pixels -> 5 bytes) with 0xAA 0x55 sync and CRC-16/CCITT-FALSE.
 *  - Double-buffered zero-copy TX (2 x 336 B = 672 B SRAM) and non-blocking RX ring buffer.
 *  - Direct port writes for 8-bit X/Y DACs (exact pin map from existing 2025/v4 firmware).
 *  - Fast direct-register ADC on A6 (default prescaler 32 = 500 kHz = 26 us/sample; selectable 16/32/64/128).
 *  - Immediate Stop ('E') mid-line, automatic end-of-frame stop with X=0, Y=0 reset.
 */

#include <Arduino.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <string.h>

// ===== Single Baud Rate Constant (match in HTML dropdown) =====
// Supported exact U2X0 rates at 16 MHz: 2000000UL, 1000000UL (default), 500000UL, 115200UL
#define AFM_BAUD 1000000UL

#define FW_MAJOR 1
#define FW_MINOR 3

// Release version string, reported by the 'Q' version query (see sendVersion).
#define FW_VERSION_STRING "Stromlingo_FastSine 2027.1"

// Packet types (Arduino -> Host)
#define MSG_INFO 0x01
#define MSG_ACK  0x02
#define MSG_LINE 0x03
#define MSG_DONE 0x04
#define MSG_FES  0x05
#define MSG_FES_STREAM 0x06
#define MSG_FES_STATUS 0x07
#define MSG_RETRACE 0x08
#define MSG_FULL_PERIOD 0x09

// Max packet: 2 sync + 1 type + 2 len + (8 hdr + 320 packed px) + 2 crc = 335 bytes
#define MAX_PKT_SIZE 340

// ===== Exact Pin Map (verified against 2025_Arduino_Firmware_for_HTML_Control.ino & Streamlined_AFM_Controller_v4.ino) =====
// X DAC bits 0..7 -> D8, D9, D2, D3, D4, D5, D6, D7  (PORTB[1:0], PORTD[7:2]; preserves PD0/PD1 UART)
// Y DAC bits 0..7 -> D11, D10, A0, A1, A2, A3, A4, A5 (PORTB[3], PORTB[2], PORTC[5:0])
// FES analog input -> A6 (ADC6, 1 kOhm / 10 nF RC filter in front, tau = 10 us)
static const uint8_t X_PINS[8] = { 8, 9, 2, 3, 4, 5, 6, 7 };
static const uint8_t Y_PINS[8] = { 11, 10, A0, A1, A2, A3, A4, A5 };

static inline void setDACx(uint8_t val) {
  PORTD = (PORTD & 0x03) | (val & 0xFC);
  PORTB = (PORTB & 0xFC) | (val & 0x03);
}

static inline void setDACy(uint8_t val) {
  PORTC = (PORTC & 0xC0) | (val >> 2);
  PORTB = (PORTB & 0xF3) | ((val & 0x01) << 3) | ((val & 0x02) << 1);
}

// ===== PROGMEM Sinusoidal Half-Line Weights (128 symmetric entries, sum = 32768, full half-line = 65536) =====
// w[i] = round( (65536 / pi) * (acos(1 - 2*(i+1)/256) - acos(1 - 2*i/256)) )
static const uint16_t SINE_HALF_W[128] PROGMEM = {
  2609, 1083,  833,  704,  621,  563,  518,  483,
   455,  431,  411,  393,  378,  365,  353,  342,
   332,  323,  315,  307,  300,  294,  288,  282,
   277,  272,  268,  263,  259,  255,  252,  248,
   245,  242,  239,  236,  233,  230,  228,  226,
   223,  221,  219,  217,  215,  213,  211,  210,
   208,  206,  205,  203,  202,  200,  199,  198,
   196,  195,  194,  193,  192,  191,  190,  189,
   188,  187,  186,  185,  184,  183,  182,  182,
   181,  180,  179,  179,  178,  177,  177,  176,
   176,  175,  174,  174,  173,  173,  172,  172,
   171,  171,  170,  170,  170,  169,  169,  168,
   168,  168,  167,  167,  167,  167,  166,  166,
   166,  166,  165,  165,  165,  165,  165,  164,
   164,  164,  164,  164,  164,  164,  163,  163,
   163,  163,  163,  163,  163,  163,  163,  163
};

static inline uint16_t getSineW256(uint8_t idx) {
  uint8_t sym = (idx < 128) ? idx : (255 - idx);
  return pgm_read_word(&SINE_HALF_W[sym]);
}

// Integrated sinusoidal weight for step k of nx total steps (sum over k=0..nx-1 is 65536)
static uint16_t getSineWeight(uint16_t k, uint16_t nx) {
  if (nx == 256) return getSineW256((uint8_t)k);
  if (nx == 128) {
    uint8_t b = (uint8_t)(k << 1);
    return getSineW256(b) + getSineW256(b + 1);
  }
  if (nx == 64) {
    uint8_t b = (uint8_t)(k << 2);
    return getSineW256(b) + getSineW256(b + 1) + getSineW256(b + 2) + getSineW256(b + 3);
  }
  uint16_t i0 = (uint16_t)(((uint32_t)k * 256UL) / nx);
  uint16_t i1 = (uint16_t)(((uint32_t)(k + 1) * 256UL) / nx);
  uint16_t acc = 0;
  for (uint16_t i = i0; i < i1; ++i) {
    acc += getSineW256((uint8_t)i);
  }
  return acc;
}

// ===== v1.3 PROGMEM Full-Period Uniform-Time Sine Position Table (256 entries, 0..255) =====
// SINE_POS_256[i] = round(127.5 * (1 - cos(2*pi*i/256)))
static const uint8_t SINE_POS_256[256] PROGMEM = {
    0,   0,   0,   0,   1,   1,   1,   2,   2,   3,   4,   5,   5,   6,   7,   9,
   10,  11,  12,  14,  15,  17,  18,  20,  21,  23,  25,  27,  29,  31,  33,  35,
   37,  40,  42,  44,  47,  49,  52,  54,  57,  59,  62,  65,  67,  70,  73,  76,
   79,  82,  85,  88,  90,  93,  97, 100, 103, 106, 109, 112, 115, 118, 121, 124,
  127, 131, 134, 137, 140, 143, 146, 149, 152, 155, 158, 162, 165, 167, 170, 173,
  176, 179, 182, 185, 188, 190, 193, 196, 198, 201, 203, 206, 208, 211, 213, 215,
  218, 220, 222, 224, 226, 228, 230, 232, 234, 235, 237, 238, 240, 241, 243, 244,
  245, 246, 248, 249, 250, 250, 251, 252, 253, 253, 254, 254, 254, 255, 255, 255,
  255, 255, 255, 255, 254, 254, 254, 253, 253, 252, 251, 250, 250, 249, 248, 246,
  245, 244, 243, 241, 240, 238, 237, 235, 234, 232, 230, 228, 226, 224, 222, 220,
  218, 215, 213, 211, 208, 206, 203, 201, 198, 196, 193, 190, 188, 185, 182, 179,
  176, 173, 170, 167, 165, 162, 158, 155, 152, 149, 146, 143, 140, 137, 134, 131,
  128, 124, 121, 118, 115, 112, 109, 106, 103, 100,  97,  93,  90,  88,  85,  82,
   79,  76,  73,  70,  67,  65,  62,  59,  57,  54,  52,  49,  47,  44,  42,  40,
   37,  35,  33,  31,  29,  27,  25,  23,  21,  20,  18,  17,  15,  14,  12,  11,
   10,   9,   7,   6,   5,   5,   4,   3,   2,   2,   1,   1,   1,   0,   0,   0
};

static inline uint8_t sinePosFromPhase16(uint16_t ph) {
  uint8_t idx = (uint8_t)(ph >> 8);
  uint8_t frac = (uint8_t)(ph & 0xFF);
  uint8_t v0 = pgm_read_byte(&SINE_POS_256[idx]);
  uint8_t v1 = pgm_read_byte(&SINE_POS_256[(uint8_t)(idx + 1)]);
  return (uint8_t)(((uint16_t)v0 * (256U - frac) + (uint16_t)v1 * frac + 128U) >> 8);
}

// ===== Fast CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) via 16-entry nibble table =====
static const uint16_t CRC16_NIB[16] PROGMEM = {
  0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
  0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF
};

static uint16_t crc16_update(uint16_t crc, uint8_t b) {
  uint8_t hi = (uint8_t)(crc >> 12) ^ (b >> 4);
  crc = (crc << 4) ^ pgm_read_word(&CRC16_NIB[hi & 0x0F]);
  hi = (uint8_t)(crc >> 12) ^ (b & 0x0F);
  crc = (crc << 4) ^ pgm_read_word(&CRC16_NIB[hi & 0x0F]);
  return crc;
}

static uint16_t crc16_compute(const uint8_t *data, uint16_t len) {
  uint16_t crc = 0xFFFF;
  for (uint16_t i = 0; i < len; ++i) {
    crc = crc16_update(crc, data[i]);
  }
  return crc;
}

// ===== Direct-Register Double-Buffered UART (no Arduino HardwareSerial overhead) =====
static uint8_t txBuf[2][MAX_PKT_SIZE];
static volatile uint8_t txActive = 0;
static volatile uint8_t txBufIdx = 0;
static volatile uint16_t txPos = 0;
static volatile uint16_t txLen = 0;

#define RX_BUF_MASK 31
static volatile uint8_t rxRing[32];
static volatile uint8_t rxHead = 0;
static volatile uint8_t rxTail = 0;

ISR(USART_UDRE_vect) {
  uint16_t p = txPos;
  if (p < txLen) {
    UDR0 = txBuf[txBufIdx][p];
    txPos = p + 1;
  } else {
    UCSR0B &= ~(1 << UDRIE0);
    txActive = 0;
  }
}

ISR(USART_RX_vect) {
  uint8_t b = UDR0;
  uint8_t next = (rxHead + 1) & RX_BUF_MASK;
  if (next != rxTail) {
    rxRing[rxHead] = b;
    rxHead = next;
  }
}

static void uartInit(void) {
  uint16_t ubrr = (uint16_t)(((F_CPU + 4UL * AFM_BAUD) / (8UL * AFM_BAUD)) - 1UL);
  UCSR0A = (1 << U2X0);
  UBRR0H = (uint8_t)(ubrr >> 8);
  UBRR0L = (uint8_t)(ubrr & 0xFF);
  UCSR0C = (1 << UCSZ01) | (1 << UCSZ00); // 8N1
  UCSR0B = (1 << RXEN0) | (1 << TXEN0) | (1 << RXCIE0);
}

static inline bool rxAvailable(void) {
  return rxHead != rxTail;
}

static inline uint8_t rxRead(void) {
  uint8_t b = rxRing[rxTail];
  rxTail = (rxTail + 1) & RX_BUF_MASK;
  return b;
}

static inline void waitTxDone(void) {
  while (txActive) { /* wait for UDRE ISR */ }
}

static void startTx(uint8_t bufIdx, uint16_t len) {
  waitTxDone();
  cli();
  txBufIdx = bufIdx;
  txPos = 0;
  txLen = len;
  txActive = 1;
  UCSR0B |= (1 << UDRIE0);
  sei();
}

// Finalize header & CRC16 into buf[0..len+6] and return total packet length
static uint16_t finalizePacket(uint8_t *buf, uint8_t type, uint16_t payloadLen) {
  buf[0] = 0xAA;
  buf[1] = 0x55;
  buf[2] = type;
  buf[3] = (uint8_t)(payloadLen & 0xFF);
  buf[4] = (uint8_t)(payloadLen >> 8);
  uint16_t crc = crc16_compute(&buf[2], payloadLen + 3);
  buf[5 + payloadLen]     = (uint8_t)(crc & 0xFF);
  buf[5 + payloadLen + 1] = (uint8_t)(crc >> 8);
  return payloadLen + 7;
}

// ===== Fast Direct-Register ADC on A6 (ADC6) =====
static uint8_t cfgAdcPresc = 32; // 16, 32, 64, 128
static uint8_t cfgAdcAvg   = 1;  // 1, 2, 4
static uint16_t adcSampleUs = 26;

static void applyAdcConfig(uint8_t presc, uint8_t avg) {
  uint8_t adps;
  if (presc <= 16) {
    cfgAdcPresc = 16;  adps = (1 << ADPS2); adcSampleUs = 14;
  } else if (presc <= 32) {
    cfgAdcPresc = 32;  adps = (1 << ADPS2) | (1 << ADPS0); adcSampleUs = 27;
  } else if (presc <= 64) {
    cfgAdcPresc = 64;  adps = (1 << ADPS2) | (1 << ADPS1); adcSampleUs = 54;
  } else {
    cfgAdcPresc = 128; adps = (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0); adcSampleUs = 108;
  }
  cfgAdcAvg = (avg >= 4) ? 4 : ((avg >= 2) ? 2 : 1);
  ADMUX = (1 << REFS0) | 6; // AVcc ref, right-adjusted, ADC6 (A6)
  ADCSRA = (1 << ADEN) | adps;
  // Dummy conversion to settle S/H
  ADCSRA |= (1 << ADSC);
  while (ADCSRA & (1 << ADSC)) {}
  (void)ADC;
}

static inline uint16_t readFesFast(void) {
  if (cfgAdcAvg == 1) {
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC)) {}
    return ADC;
  }
  uint16_t sum = 0;
  for (uint8_t s = 0; s < cfgAdcAvg; ++s) {
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC)) {}
    sum += ADC;
  }
  return (cfgAdcAvg == 4) ? (sum >> 2) : (sum >> 1);
}

// ===== Scan Configuration & State =====
static uint16_t cfgNx = 128;          // 64, 128, 256 (any multiple of 4 in 4..256)
static uint16_t cfgNy = 128;          // 1..256
static uint32_t cfgLineUs = 50000UL;  // Full line period (trace + retrace) in us (20 Hz default)
static uint8_t  curX = 0;
static uint8_t  curY = 0;
static bool     idleFesEnabled = true;
static bool     scanning = false;
static uint8_t  writeBuf = 0;
static bool     cfgRetrace = false;   // v1.2: also sample FES during retrace
static uint16_t cfgPhaseAdvUs = 0;    // v1.2: X command phase advance (us), 0 = off
static uint8_t  cfgScanMode   = 0;    // v1.3: 0 = v1.2 sine dwell, 1 = v1.3 full-period uniform-time sine
static uint16_t cfgFullM      = 512;  // v1.3: samples per full period (multiple of 4, 64..1024)

// ===== Small Control Packets (always use writeBuf, flip after TX) =====
static void sendInfo(void) {
  uint8_t *b = txBuf[writeBuf];
  uint8_t *p = &b[5];
  p[0] = FW_MAJOR;
  p[1] = FW_MINOR;
  uint16_t baudKhz = (uint16_t)(AFM_BAUD / 1000UL);
  p[2] = (uint8_t)(baudKhz & 0xFF);
  p[3] = (uint8_t)(baudKhz >> 8);
  const char name[] = "Stromlingo_FastSine";
  uint8_t nlen = sizeof(name) - 1;
  memcpy(&p[4], name, nlen);
  uint16_t pktLen = finalizePacket(b, MSG_INFO, 4 + nlen);
  startTx(writeBuf, pktLen);
  writeBuf ^= 1;
}

// Version query reply: packet type 0x0A, payload = FW_MAJOR, FW_MINOR, then the ASCII
// version string. The ID handshake (type 0x01, name "Stromlingo_FastSine") is unchanged,
// so older control software keeps working; it simply ignores packet type 0x0A.
#define MSG_VERSION 0x0A
static void sendVersion(void) {
  uint8_t *b = txBuf[writeBuf];
  uint8_t *p = &b[5];
  p[0] = FW_MAJOR;
  p[1] = FW_MINOR;
  const char ver[] = FW_VERSION_STRING;
  uint8_t vlen = sizeof(ver) - 1;
  memcpy(&p[2], ver, vlen);
  uint16_t pktLen = finalizePacket(b, MSG_VERSION, 2 + vlen);
  startTx(writeBuf, pktLen);
  writeBuf ^= 1;
}

static void sendAck(void) {
  uint8_t *b = txBuf[writeBuf];
  uint8_t *p = &b[5];
  p[0] = (uint8_t)(cfgNx & 0xFF);
  p[1] = (uint8_t)(cfgNx >> 8);
  p[2] = (uint8_t)(cfgNy & 0xFF);
  p[3] = (uint8_t)(cfgNy >> 8);
  p[4] = (uint8_t)(cfgLineUs & 0xFF);
  p[5] = (uint8_t)((cfgLineUs >> 8) & 0xFF);
  p[6] = (uint8_t)((cfgLineUs >> 16) & 0xFF);
  p[7] = (uint8_t)((cfgLineUs >> 24) & 0xFF);
  p[8] = cfgAdcPresc;
  p[9] = cfgAdcAvg;
  p[10] = cfgScanMode;
  p[11] = (uint8_t)(cfgFullM & 0xFF);
  p[12] = (uint8_t)(cfgFullM >> 8);
  uint16_t pktLen = finalizePacket(b, MSG_ACK, 13);
  startTx(writeBuf, pktLen);
  writeBuf ^= 1;
}

static void sendDone(uint16_t linesSent, uint8_t reason) {
  uint8_t *b = txBuf[writeBuf];
  uint8_t *p = &b[5];
  p[0] = (uint8_t)(linesSent & 0xFF);
  p[1] = (uint8_t)(linesSent >> 8);
  p[2] = reason;
  uint16_t pktLen = finalizePacket(b, MSG_DONE, 3);
  startTx(writeBuf, pktLen);
  writeBuf ^= 1;
}

// ===== v1.1 idle FES stream for alignment =====
// Commands:
//   F 1 / F 0              start / stop the idle stream (existing command)
//   L <rate> [avg] [en]    set rate (100, 500, 1000, 2000 Hz), averaging (1, 2, 4, 8),
//                          and optionally enable (1) or disable (0) the stream.
// Type 0x06 payload (little endian):
//   0..1 sequence, 2..3 rate Hz, 4 sample count, 5 averaging, 6 X DAC, 7 Y DAC,
//   8..11 micros() of first sample, 12..13 cumulative dropped samples,
//   14.. packed 10-bit samples (4 samples -> 5 bytes, same packing as scan lines).
// X/Y outputs are never changed while streaming.
static uint16_t fesRate = 1000;
static uint32_t fesPeriodUs = 1000;
static uint8_t  fesAvg = 1;
static uint8_t  fesBatch = 16;
static uint8_t  fesCount = 0;
static uint8_t  fesPacked[40];
static uint16_t fesSeq = 0;
static uint16_t fesDropped = 0;
static uint32_t fesNextUs = 0;
static uint32_t fesFirstUs = 0;
static bool     fesRestart = true;

static void resetFesSchedule(void) {
  fesCount = 0;
  fesRestart = true;
}

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void sendFesStatus(void) {
  uint8_t *b = txBuf[writeBuf];
  uint8_t *p = &b[5];
  put16(&p[0], fesRate);
  p[2] = fesAvg;
  p[3] = idleFesEnabled ? 1 : 0;
  p[4] = fesBatch;
  uint16_t pktLen = finalizePacket(b, MSG_FES_STATUS, 5);
  startTx(writeBuf, pktLen);
  writeBuf ^= 1;
}

static void serviceFesStream(void) {
  uint32_t now = micros();
  if (fesRestart) {
    fesRestart = false;
    fesNextUs = now;
    fesCount = 0;
  }
  if (!idleFesEnabled) return;
  int32_t late = (int32_t)(now - fesNextUs);
  if (late < 0) return;

  if (late >= (int32_t)fesPeriodUs) {
    uint32_t missed = (uint32_t)late / fesPeriodUs;
    fesDropped += (uint16_t)missed;
    fesNextUs += missed * fesPeriodUs;
    fesDropped += fesCount;
    fesCount = 0; // discard partial batch across a gap
    ++fesSeq;     // signal discontinuity to the host
  }
  uint32_t sampleUs = micros();
  fesNextUs += fesPeriodUs;

  uint16_t sum = 0;
  for (uint8_t i = 0; i < fesAvg; ++i) {
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC)) {}
    sum += ADC;
  }
  uint16_t v = sum;
  if (fesAvg == 2) v = (sum + 1) >> 1;
  else if (fesAvg == 4) v = (sum + 2) >> 2;
  else if (fesAvg == 8) v = (sum + 4) >> 3;

  if (fesCount == 0) fesFirstUs = sampleUs;
  uint8_t slot = fesCount & 3;
  uint8_t base = (uint8_t)((fesCount >> 2) * 5);
  fesPacked[base + slot] = (uint8_t)v;
  if (slot == 0) fesPacked[base + 4] = 0;
  fesPacked[base + 4] |= (uint8_t)(((v >> 8) & 3) << (slot << 1));
  ++fesCount;

  if (fesCount >= fesBatch) {
    if (txActive) {
      fesDropped += fesCount; // never block the idle loop
    } else {
      uint8_t *b = txBuf[writeBuf];
      uint8_t *p = &b[5];
      uint8_t n = (uint8_t)((fesCount >> 2) * 5);
      put16(&p[0], fesSeq);
      put16(&p[2], fesRate);
      p[4] = fesCount;
      p[5] = fesAvg;
      p[6] = curX;
      p[7] = curY;
      for (uint8_t i = 0; i < 4; ++i) p[8 + i] = (uint8_t)(fesFirstUs >> (8 * i));
      put16(&p[12], fesDropped);
      memcpy(&p[14], fesPacked, n);
      uint16_t pktLen = finalizePacket(b, MSG_FES_STREAM, 14 + n);
      startTx(writeBuf, pktLen);
      writeBuf ^= 1;
    }
    ++fesSeq;
    fesCount = 0;
  }
}

// ===== Immediate Stop Check During Scan =====
static inline bool checkAbort(void) {
  while (rxAvailable()) {
    uint8_t c = rxRead();
    if (c == 'E' || c == 'e') {
      return true;
    }
  }
  return false;
}

// ===== v1.2 phase advance =====
// If the piezo/FES lags the X command by tau, commanding the position that the
// sine trajectory reaches tau later makes the real position match the nominal one.
// Fraction of the half-line elapsed at the END of dwell k (Q16).
static uint16_t sineCumEndQ16(uint16_t k, uint16_t nx) {
  uint32_t acc = 0;
  for (uint16_t i = 0; i <= k; ++i) acc += getSineWeight(i, nx);
  return (acc > 65535UL) ? 65535 : (uint16_t)acc;
}

// Nominal X fraction (Q16, 0..65535) at trajectory fraction fQ16 of the half-line.
static uint16_t sineFracAtQ16(uint16_t fQ16) {
  uint32_t target = fQ16;
  uint32_t acc = 0;
  for (uint16_t i = 0; i < 256; ++i) {
    uint16_t w = getSineW256((uint8_t)i);
    if (acc + w > target || i == 255) {
      uint32_t within = (w > 0 && target > acc) ? ((target - acc) << 8) / w : 0;
      if (within > 255) within = 255;
      return (uint16_t)(((uint32_t)i << 8) + within);
    }
    acc += w;
  }
  return 65535;
}

static uint8_t xIndexToDac(uint16_t k, uint16_t nx, uint16_t xStepFp) {
  if (nx == 256) return (uint8_t)k;
  if (nx == 128) return (uint8_t)(k << 1);
  if (nx == 64)  return (uint8_t)(k << 2);
  return (uint8_t)(((uint32_t)k * xStepFp) >> 8);
}

// Output X for trace pixel k (forward) with phase advance.
static void setTraceXAdvanced(uint16_t k, uint16_t nx, uint16_t xStepFp, uint32_t halfUs) {
  uint8_t dac = xIndexToDac(k, nx, xStepFp);
  if (cfgPhaseAdvUs > 0 && halfUs > 0) {
    uint32_t fAdv = (uint32_t)sineCumEndQ16(k, nx) + ((uint32_t)cfgPhaseAdvUs << 16) / halfUs;
    if (fAdv >= 65535UL) {
      dac = 255;
    } else {
      uint16_t fr = sineFracAtQ16((uint16_t)fAdv);      // 0..65535 over X
      dac = (uint8_t)(((uint32_t)fr * 255UL + 32768UL) >> 16);
    }
  }
  curX = dac;
  setDACx(dac);
}

// Output X for retrace step k (backward). Advance moves further toward X=0.
static void setRetraceXAdvanced(uint16_t k, uint16_t nx, uint16_t xStepFp, uint32_t halfUs) {
  uint8_t dac = xIndexToDac(k, nx, xStepFp);
  if (cfgPhaseAdvUs > 0 && halfUs > 0) {
    // fraction of retrace half elapsed at end of dwell k = 1 - cumStart(k)/65536
    uint32_t cumEnd = sineCumEndQ16(k, nx);
    uint32_t cumStart = cumEnd - getSineWeight(k, nx);
    uint32_t g = 65535UL - cumStart;
    uint32_t gAdv = g + ((uint32_t)cfgPhaseAdvUs << 16) / halfUs;
    if (gAdv >= 65535UL) {
      dac = 0;
    } else {
      uint16_t fr = sineFracAtQ16((uint16_t)(65535UL - gAdv));
      dac = (uint8_t)(((uint32_t)fr * 255UL + 32768UL) >> 16);
    }
  }
  curX = dac;
  setDACx(dac);
}

// ===== Core High-Speed Sinusoidal Frame Scanner =====
static void runScanFrame(void) {
  uint32_t halfUs = cfgLineUs >> 1;
  uint16_t adcTotalUs = adcSampleUs * cfgAdcAvg;
  uint16_t packedBytes = (cfgNx * 5) >> 2;
  uint16_t payloadLen = 8 + packedBytes;

  // Precompute fast X step (zero 32-bit division inside pixel loop!)
  // For 256/128/64: exact uniform DAC steps (1, 2, 4 LSBs) for zero FFT quantization jitter.
  // For arbitrary nx: 8.8 fixed-point step across 0..255.
  uint16_t xStepFp = (cfgNx > 1) ? (uint16_t)((255UL << 8) / (cfgNx - 1)) : 0;

  // Reset to origin smoothly
  curX = 0;
  curY = 0;
  setDACx(0);
  setDACy(0);
  delayMicroseconds(500);

  uint16_t linesDone = 0;
  bool aborted = false;
  uint32_t prevLineStart = 0;

  for (uint16_t y = 0; y < cfgNy; ++y) {
    if (cfgNy == 256)      curY = (uint8_t)y;
    else if (cfgNy == 128) curY = (uint8_t)(y << 1);
    else if (cfgNy == 64)  curY = (uint8_t)(y << 2);
    else curY = (cfgNy > 1) ? (uint8_t)(((uint32_t)y * 255UL + (cfgNy - 1) / 2) / (cfgNy - 1)) : 0;
    setDACy(curY);

    // Ensure our target write buffer is free (with double-buffering it already is!)
    while (txActive && txBufIdx == writeBuf) {
      if (checkAbort()) { aborted = true; break; }
    }
    if (aborted) break;

    uint8_t *buf = txBuf[writeBuf];
    uint8_t *hdr = &buf[5];
    uint8_t *pxOut = &buf[13];

    uint32_t tLineStart = micros();
    uint32_t tNext = tLineStart;

    // ----- TRACE (forward 0 -> 255, sinusoidal dwell, sample FES) -----
    uint8_t msbPack = 0;
    uint16_t xAcc = 0;
    for (uint16_t k = 0; k < cfgNx; ++k) {
      if (checkAbort()) { aborted = true; break; }

      uint8_t xDac;
      if (cfgNx == 256)      xDac = (uint8_t)k;
      else if (cfgNx == 128) xDac = (uint8_t)(k << 1);
      else if (cfgNx == 64)  xDac = (uint8_t)(k << 2);
      else { xDac = (uint8_t)(xAcc >> 8); xAcc += xStepFp; }
      if (cfgPhaseAdvUs > 0) setTraceXAdvanced(k, cfgNx, xStepFp, halfUs);
      else { curX = xDac; setDACx(xDac); }

      uint16_t w = getSineWeight(k, cfgNx);
      uint32_t dt = ((uint32_t)halfUs * (uint32_t)w) >> 16;
      tNext += dt;

      // Wait until just before end of dwell so piezo & 10 us RC filter settle before ADC
      if (dt > (uint32_t)adcTotalUs + 4UL) {
        uint32_t tSample = tNext - adcTotalUs;
        while ((int32_t)(micros() - tSample) < 0) {
          if (checkAbort()) { aborted = true; break; }
        }
        if (aborted) break;
      }

      uint16_t val = readFesFast();

      // Pack 4 x 10-bit pixels into 5 bytes (4 low bytes + 1 MSB byte)
      uint8_t slot = (uint8_t)(k & 3);
      *pxOut++ = (uint8_t)(val & 0xFF);
      msbPack |= (uint8_t)(((val >> 8) & 0x03) << (slot << 1));
      if (slot == 3) {
        *pxOut++ = msbPack;
        msbPack = 0;
      }

      // Finish remaining dwell; resync if ADC-limited
      int32_t rem = (int32_t)(tNext - micros());
      if (rem > 0) {
        while ((int32_t)(micros() - tNext) < 0) {}
      } else {
        tNext = micros();
      }
    }
    if (aborted) break;

    // Report true measured full-line period (from previous line start on y>0, or 2*trace on y==0)
    uint32_t traceUs = micros() - tLineStart;
    uint32_t measLineUs = (y > 0) ? (tLineStart - prevLineStart) : (traceUs << 1);
    prevLineStart = tLineStart;

    hdr[0] = (uint8_t)(y & 0xFF);
    hdr[1] = (uint8_t)(y >> 8);
    hdr[2] = (uint8_t)(cfgNx & 0xFF);
    hdr[3] = (uint8_t)(cfgNx >> 8);
    hdr[4] = (uint8_t)(measLineUs & 0xFF);
    hdr[5] = (uint8_t)((measLineUs >> 8) & 0xFF);
    hdr[6] = (uint8_t)((measLineUs >> 16) & 0xFF);
    hdr[7] = (uint8_t)((measLineUs >> 24) & 0xFF);

    uint16_t pktLen = finalizePacket(buf, MSG_LINE, payloadLen);

    // Kick off non-blocking UART TX in background while we perform smooth sinusoidal retrace!
    startTx(writeBuf, pktLen);
    writeBuf ^= 1;
    linesDone = y + 1;

    // ----- RETRACE (backward 255 -> 0, sinusoidal dwell, UART TX runs in ISR) -----
    // v1.2: optional retrace capture. Samples are packed in spatial order (index k)
    // into the free TX buffer, which the trace packet is not using.
    uint8_t *rbuf = txBuf[writeBuf];
    uint8_t *rpx = &rbuf[13];
    uint8_t rmsb[64];
    for (uint8_t i = 0; i < 64; ++i) rmsb[i] = 0;
    tNext = micros();
    uint16_t xAccRev = (uint16_t)((cfgNx - 1) * xStepFp);
    for (int16_t k = (int16_t)cfgNx - 1; k >= 0; --k) {
      if (checkAbort()) { aborted = true; break; }

      uint8_t xDac;
      if (cfgNx == 256)      xDac = (uint8_t)k;
      else if (cfgNx == 128) xDac = (uint8_t)(k << 1);
      else if (cfgNx == 64)  xDac = (uint8_t)(k << 2);
      else { xDac = (uint8_t)(xAccRev >> 8); xAccRev -= xStepFp; }
      if (cfgPhaseAdvUs > 0) setRetraceXAdvanced((uint16_t)k, cfgNx, xStepFp, halfUs);
      else { curX = xDac; setDACx(xDac); }

      uint16_t w = getSineWeight((uint16_t)k, cfgNx);
      uint32_t dt = ((uint32_t)halfUs * (uint32_t)w) >> 16;
      tNext += dt;

      if (cfgRetrace) {
        // Same sampling rule as the trace: just before the end of the dwell.
        uint16_t wr = getSineWeight((uint16_t)k, cfgNx);
        uint32_t dtr = ((uint32_t)halfUs * (uint32_t)wr) >> 16;
        if (dtr > (uint32_t)adcTotalUs + 4UL) {
          uint32_t tSample = tNext - adcTotalUs;
          while ((int32_t)(micros() - tSample) < 0) {
            if (checkAbort()) { aborted = true; break; }
          }
          if (aborted) break;
        }
        uint16_t val = readFesFast();
        uint8_t slot = (uint8_t)(k & 3);
        rpx[(k >> 2) * 5 + slot] = (uint8_t)(val & 0xFF);
        rmsb[k >> 2] |= (uint8_t)(((val >> 8) & 0x03) << (slot << 1));
      }

      while ((int32_t)(micros() - tNext) < 0) {
        if (checkAbort()) { aborted = true; break; }
      }
      if (aborted) break;
    }
    if (aborted) break;

    if (cfgRetrace) {
      for (uint16_t g = 0; g < (uint16_t)(cfgNx >> 2); ++g) rpx[g * 5 + 4] = rmsb[g];
      uint8_t *rh = &rbuf[5];
      rh[0] = (uint8_t)(y & 0xFF);
      rh[1] = (uint8_t)(y >> 8);
      rh[2] = (uint8_t)(cfgNx & 0xFF);
      rh[3] = (uint8_t)(cfgNx >> 8);
      rh[4] = (uint8_t)(measLineUs & 0xFF);
      rh[5] = (uint8_t)((measLineUs >> 8) & 0xFF);
      rh[6] = (uint8_t)((measLineUs >> 16) & 0xFF);
      rh[7] = (uint8_t)((measLineUs >> 24) & 0xFF);
      uint16_t rLen = finalizePacket(rbuf, MSG_RETRACE, payloadLen);
      startTx(writeBuf, rLen);   // waits until the trace packet has left
      writeBuf ^= 1;
    }
  }

  // Always reset X=0, Y=0 and notify host
  curX = 0;
  curY = 0;
  setDACx(0);
  setDACy(0);
  scanning = false;
  resetFesSchedule();
  ++fesSeq; // new segment after scanning
  waitTxDone();
  sendDone(linesDone, aborted ? 1 : 0);
}


// ===== v1.3 Full-Period Uniform-Time Sinusoidal Frame Scanner =====
// Drives X continuously from SINE_POS_256 using Timer1 (CTC, prescaler 8 = 0.5 us/tick)
// with Bresenham tick spacing (zero cumulative drift). Steps Y once per period at m=0
// (commanded X=0 turnaround). Samples FES at uniform time across the entire period (M
// samples, multiple of 4, 64..1024) and streams in <=256-sample chunks (MSG_FULL_PERIOD)
// with incremental CRC-16 computed during ADC conversion so there is zero inter-chunk gap.
static void runFullPeriodScanFrame(void) {
  const uint16_t M = cfgFullM;
  const uint32_t totalTicks = cfgLineUs * 2UL; // 0.5 us per Timer1 tick (prescaler 8)
  uint32_t baseTicks = totalTicks / M;
  uint32_t remTicks  = totalTicks % M;
  if (baseTicks < 2UL)     { baseTicks = 2UL;     remTicks = 0; }
  if (baseTicks > 65534UL) { baseTicks = 65534UL; remTicks = 0; }

  const uint16_t phStep = (uint16_t)(65536UL / M);
  const uint16_t phRem  = (uint16_t)(65536UL % M);

  // Smoothly reset to origin
  curX = 0;
  curY = 0;
  setDACx(0);
  setDACy(0);
  delayMicroseconds(500);

  // Configure Timer1: CTC mode (WGM12=1), COM1A/B=0 (D9/D10 stay normal GPIO), prescaler 8
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1  = 0;
  OCR1A  = (uint16_t)(baseTicks - 1UL);
  TIFR1  = (1 << OCF1A);
  TCCR1B = (1 << WGM12) | (1 << CS11);

  uint16_t linesDone = 0;
  bool aborted = false;
  uint32_t tickErr = 0;

  // One silent warm-up period so X piezo enters steady-state sinusoidal motion before y=0
  uint32_t prevLineStart = micros();
  {
    uint16_t ph = 0;
    uint16_t phErr = 0;
    for (uint16_t m = 0; m < M; ++m) {
      while (!(TIFR1 & (1 << OCF1A))) {
        if (checkAbort()) { aborted = true; break; }
      }
      if (aborted) break;
      TIFR1 = (1 << OCF1A);
      uint16_t st = (uint16_t)baseTicks;
      tickErr += remTicks;
      if (tickErr >= M) { tickErr -= M; ++st; }
      OCR1A = st - 1U;

      curX = sinePosFromPhase16(ph);
      setDACx(curX);
      ph = (uint16_t)(ph + phStep);
      phErr += phRem;
      if (phErr >= M) { phErr -= M; ++ph; }
    }
  }

  for (uint16_t y = 0; y < cfgNy && !aborted; ++y) {
    // Step Y at m=0 (commanded X=0 turnaround, dX/dt=0)
    if (cfgNy == 256)      curY = (uint8_t)y;
    else if (cfgNy == 128) curY = (uint8_t)(y << 1);
    else if (cfgNy == 64)  curY = (uint8_t)(y << 2);
    else curY = (cfgNy > 1) ? (uint8_t)(((uint32_t)y * 255UL + (cfgNy - 1) / 2) / (cfgNy - 1)) : 0;
    setDACy(curY);

    uint32_t tLineStart = micros();
    uint32_t measPeriodUs = tLineStart - prevLineStart;
    prevLineStart = tLineStart;

    uint16_t ph = 0;
    uint16_t phErr = 0;

    for (uint16_t offset = 0; offset < M && !aborted; offset += 256) {
      uint16_t count = (uint16_t)((M - offset > 256) ? 256 : (M - offset));
      uint16_t packedBytes = (uint16_t)((count * 5U) >> 2);
      uint16_t payloadLen  = (uint16_t)(12U + packedBytes);
      uint16_t pktLen      = (uint16_t)(payloadLen + 7U);

      while (txActive && txBufIdx == writeBuf) {
        if (checkAbort()) { aborted = true; break; }
      }
      if (aborted) break;

      uint8_t *buf = txBuf[writeBuf];
      uint8_t *pxOut = &buf[17];
      uint8_t msbPack = 0;
      uint16_t chunkCrc = 0xFFFF;
      uint16_t prevVal = 0;

      for (uint16_t j = 0; j < count; ++j) {
        while (!(TIFR1 & (1 << OCF1A))) {
          if (checkAbort()) { aborted = true; break; }
        }
        if (aborted) break;
        TIFR1 = (1 << OCF1A);

        uint16_t st = (uint16_t)baseTicks;
        tickErr += remTicks;
        if (tickErr >= M) { tickErr -= M; ++st; }
        OCR1A = st - 1U;

        curX = sinePosFromPhase16(ph);
        setDACx(curX);
        ph = (uint16_t)(ph + phStep);
        phErr += phRem;
        if (phErr >= M) { phErr -= M; ++ph; }

        // Start first ADC conversion immediately; do header/packing/CRC work while ADC runs!
        ADCSRA |= (1 << ADSC);

        if (j == 0) {
          buf[0] = 0xAA;
          buf[1] = 0x55;
          buf[2] = MSG_FULL_PERIOD;
          buf[3] = (uint8_t)(payloadLen & 0xFF);
          buf[4] = (uint8_t)(payloadLen >> 8);
          buf[5]  = (uint8_t)(y & 0xFF);
          buf[6]  = (uint8_t)(y >> 8);
          buf[7]  = (uint8_t)(M & 0xFF);
          buf[8]  = (uint8_t)(M >> 8);
          buf[9]  = (uint8_t)(offset & 0xFF);
          buf[10] = (uint8_t)(offset >> 8);
          buf[11] = (uint8_t)(count & 0xFF);
          buf[12] = (uint8_t)(count >> 8);
          buf[13] = (uint8_t)(measPeriodUs & 0xFF);
          buf[14] = (uint8_t)((measPeriodUs >> 8) & 0xFF);
          buf[15] = (uint8_t)((measPeriodUs >> 16) & 0xFF);
          buf[16] = (uint8_t)((measPeriodUs >> 24) & 0xFF);
          chunkCrc = crc16_compute(&buf[2], 15);
        } else {
          uint8_t slot = (uint8_t)((j - 1U) & 3U);
          uint8_t lo = (uint8_t)(prevVal & 0xFF);
          *pxOut++ = lo;
          chunkCrc = crc16_update(chunkCrc, lo);
          msbPack |= (uint8_t)(((prevVal >> 8) & 0x03) << (slot << 1));
          if (slot == 3) {
            *pxOut++ = msbPack;
            chunkCrc = crc16_update(chunkCrc, msbPack);
            msbPack = 0;
          }
        }

        // Wait for first ADC conversion, plus any extra averaging conversions
        while (ADCSRA & (1 << ADSC)) {}
        uint16_t curVal = ADC;
        if (cfgAdcAvg > 1) {
          uint16_t sum = curVal;
          for (uint8_t s = 1; s < cfgAdcAvg; ++s) {
            ADCSRA |= (1 << ADSC);
            while (ADCSRA & (1 << ADSC)) {}
            sum += ADC;
          }
          curVal = (cfgAdcAvg == 4) ? (sum >> 2) : (sum >> 1);
        }
        prevVal = curVal;
      }
      if (aborted) break;

      // Pack final sample of chunk (j = count - 1, always slot == 3 since count % 4 == 0)
      {
        uint8_t lo = (uint8_t)(prevVal & 0xFF);
        *pxOut++ = lo;
        chunkCrc = crc16_update(chunkCrc, lo);
        msbPack |= (uint8_t)(((prevVal >> 8) & 0x03) << 6);
        *pxOut++ = msbPack;
        chunkCrc = crc16_update(chunkCrc, msbPack);
      }

      buf[5 + payloadLen]     = (uint8_t)(chunkCrc & 0xFF);
      buf[5 + payloadLen + 1] = (uint8_t)(chunkCrc >> 8);
      startTx(writeBuf, pktLen);
      writeBuf ^= 1;
    }
    if (!aborted) linesDone = y + 1;
  }

  // Stop Timer1 and return X/Y to 0
  TCCR1B = 0;
  TCCR1A = 0;
  curX = 0;
  curY = 0;
  setDACx(0);
  setDACy(0);
  scanning = false;
  resetFesSchedule();
  ++fesSeq;
  waitTxDone();
  sendDone(linesDone, aborted ? 1 : 0);
}

// ===== Lightweight Non-Blocking ASCII Command Parser =====
static char cmdLine[48];
static uint8_t cmdLen = 0;

static uint32_t parseU32(const char *&s) {
  while (*s == ' ' || *s == '	') ++s;
  uint32_t v = 0;
  while (*s >= '0' && *s <= '9') {
    v = v * 10UL + (uint32_t)(*s - '0');
    ++s;
  }
  return v;
}

static void handleCommand(const char *line) {
  while (*line == ' ' || *line == '	') ++line;
  char cmd = *line;
  if (!cmd) return;
  const char *arg = line + 1;

  switch (cmd) {
    case 'V':
    case 'v':
      sendInfo();
      break;

    case 'Q':
    case 'q':
      sendVersion();
      break;

    case 'C':
    case 'c': {
      uint32_t nx = parseU32(arg);
      uint32_t ny = parseU32(arg);
      uint32_t lus = parseU32(arg);
      uint32_t presc = parseU32(arg);
      uint32_t avg = parseU32(arg);

      if (nx >= 4 && nx <= 256) {
        cfgNx = (uint16_t)(nx & ~3UL); // multiple of 4 for 10-bit packing
        if (cfgNx < 4) cfgNx = 4;
      }
      if (ny >= 1 && ny <= 256) {
        cfgNy = (uint16_t)ny;
      }
      if (lus >= 2000UL && lus <= 5000000UL) {
        cfgLineUs = lus;
      }
      if (presc > 0 || avg > 0) {
        applyAdcConfig(presc ? (uint8_t)presc : cfgAdcPresc, avg ? (uint8_t)avg : cfgAdcAvg);
      }
      sendAck();
      break;
    }

    case 'S':
    case 's':
      scanning = true;
      break;

    case 'E':
    case 'e':
      curX = 0;
      curY = 0;
      setDACx(0);
      setDACy(0);
      sendDone(0, 1);
      break;

    case 'X':
    case 'x': {
      uint32_t v = parseU32(arg);
      curX = (v > 255) ? 255 : (uint8_t)v;
      setDACx(curX);
      break;
    }

    case 'Y':
    case 'y': {
      uint32_t v = parseU32(arg);
      curY = (v > 255) ? 255 : (uint8_t)v;
      setDACy(curY);
      break;
    }

    case 'F':
    case 'f': {
      uint32_t v = parseU32(arg);
      idleFesEnabled = (v != 0);
      resetFesSchedule();
      sendFesStatus();
      break;
    }

    case 'L':
    case 'l': {
      uint32_t rate = parseU32(arg);
      uint32_t avg = parseU32(arg);
      while (*arg == ' ') ++arg;
      if (rate == 100 || rate == 500 || rate == 1000 || rate == 2000) {
        fesRate = (uint16_t)rate;
        fesPeriodUs = 1000000UL / rate;
        fesBatch = (rate == 100) ? 4 : ((rate == 2000) ? 32 : 16);
        resetFesSchedule();
      }
      if (avg == 1 || avg == 2 || avg == 4 || avg == 8) {
        fesAvg = (uint8_t)avg;
        resetFesSchedule();
      }
      if (*arg == '0' || *arg == '1') {
        idleFesEnabled = (*arg == '1');
        resetFesSchedule();
      }
      sendFesStatus();
      break;
    }

    case 'R':
    case 'r': {
      uint32_t v = parseU32(arg);
      cfgRetrace = (v != 0);
      sendAck();
      break;
    }

    case 'D':
    case 'd': {
      uint32_t v = parseU32(arg);
      cfgPhaseAdvUs = (v > 20000UL) ? 20000 : (uint16_t)v;
      sendAck();
      break;
    }

    case 'M':
    case 'm': {
      uint32_t mode = parseU32(arg);
      uint32_t mSamp = parseU32(arg);
      cfgScanMode = (mode != 0) ? 1 : 0;
      if (mSamp >= 64UL && mSamp <= 1024UL) {
        cfgFullM = (uint16_t)(mSamp & ~3UL);
      }
      sendAck();
      break;
    }

    default:
      break;
  }
}

void setup() {
  for (uint8_t i = 0; i < 8; ++i) {
    pinMode(X_PINS[i], OUTPUT);
    pinMode(Y_PINS[i], OUTPUT);
  }
  setDACx(0);
  setDACy(0);
  applyAdcConfig(32, 1); // 500 kHz ADC (26 us/sample), 1x avg
  uartInit();
  sei();
  delay(20);
  sendInfo();
}

void loop() {
  while (rxAvailable()) {
    char c = (char)rxRead();
    if (c == '\r') continue;
    if (c == '\n') {
      cmdLine[cmdLen] = '\0';
      if (cmdLen > 0) handleCommand(cmdLine);
      cmdLen = 0;
    } else if (cmdLen < sizeof(cmdLine) - 1) {
      cmdLine[cmdLen++] = c;
    }
  }

  if (scanning) {
    resetFesSchedule();
    if (cfgScanMode == 1) runFullPeriodScanFrame();
    else runScanFrame();
    return;
  }

  serviceFesStream();
}
