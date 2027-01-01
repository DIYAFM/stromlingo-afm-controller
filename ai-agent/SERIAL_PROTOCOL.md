# Serial protocol: Strømlingo FastSine firmware v1.3

Strømlinet Nano · Strømlingo DIY AFM · Control software Strømlingo FastSine 2027.1.1

This specification is derived from the firmware source [`arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino`](../arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino) and checked against the packet parser of [`html-control/Stromlingo_FastSine_2027.1.1.html`](../html-control/Stromlingo_FastSine_2027.1.1.html). Line references are to the firmware source. Items that cannot be settled from the code alone are marked **verify**.

---

## 1. Physical and serial layer

| Item | Value | Source |
|---|---|---|
| Controller | Arduino Nano, ATmega328P, 16 MHz, USB-to-serial CH340/CH341 | file header |
| Baud rate | 1,000,000 baud (`AFM_BAUD 1000000UL`) | line 27 |
| Other exact rates listed in a comment | 2,000,000, 500,000, 115,200 baud (require recompiling with another `AFM_BAUD`) | line 26 |
| Frame format | 8 data bits, no parity, 1 stop bit (8N1) | line 199 |
| Direction host → controller | ASCII text commands, line based | lines 945-1070, 1096-1110 |
| Direction controller → host | binary packets with sync, length and CRC-16 | lines 229-239 |
| Receive buffer | 32-byte ring buffer; a byte that arrives when the buffer is full is dropped | lines 163-190 |
| Command line buffer | 48 bytes; at most 47 characters per line, extra characters are discarded | lines 932, 1104 |

Opening the serial port normally resets the Arduino Nano (standard Nano auto-reset behaviour; **verify** for the board in use). The control software waits 1600 ms after opening the port before it sends `V`.

The controller outputs: X DAC bits 0..7 on D8, D9, D2, D3, D4, D5, D6, D7; Y DAC bits 0..7 on D11, D10, A0, A1, A2, A3, A4, A5. FES input: A6 (ADC6), 10-bit, AVcc reference. There is no Z output and no approach function in this firmware.

---

## 2. Commands from the host (ASCII)

### 2.1 Framing

- A command is a line of ASCII text ending with `\n` (0x0A). `\r` (0x0D) is ignored.
- Leading spaces or tabs before the command letter are skipped.
- The command letter is case-insensitive (`v` = `V`).
- Arguments are unsigned decimal integers separated by spaces or tabs. A missing argument reads as 0.
- An empty line is ignored. An unknown command letter is ignored and produces no reply.
- Commands are processed only while the controller is idle. **During a scan**, every received byte is consumed by the stop check: `E` or `e` stops the scan immediately (no line end needed); all other bytes are discarded (lines 469-476).

### 2.2 Command table

| Command | Arguments | Action | Reply | Out-of-range behaviour |
|---|---|---|---|---|
| `V` | none | ID handshake | 0x01 INFO | – |
| `Q` | none | Version query | 0x0A VERSION | – |
| `C` | `nx ny line_us presc avg` | Set scan configuration | 0x02 ACK | nx: accepted only if 4..256, then rounded down to a multiple of 4; ny: accepted only if 1..256; line_us: accepted only if 2000..5000000. Otherwise the previous value is kept. |
| `M` | `mode [samples]` | Set scan mode | 0x02 ACK | mode 0 → v1.2 trace-only sine; any non-zero mode → v1.3 full-period sine. samples accepted only if 64..1024, then rounded down to a multiple of 4; otherwise M is kept. |
| `R` | `0` or `1` | Retrace capture in v1.2 mode | 0x02 ACK | non-zero = on |
| `D` | `us` | X command phase advance in v1.2 mode | 0x02 ACK | values above 20000 are limited to 20000 |
| `S` | none | Start a scan with the current configuration | LINE/RETRACE or FULL PERIOD packets, then 0x04 DONE | – |
| `E` | none | Stop: sets X = 0, Y = 0 | 0x04 DONE with lines = 0, reason = 1 (when idle); during a scan, DONE with the lines sent and reason 1 | – |
| `X` | `value` | Set X DAC while idle | none | values above 255 are limited to 255 |
| `Y` | `value` | Set Y DAC while idle | none | values above 255 are limited to 255 |
| `F` | `0` or `1` | Idle FES stream off/on | 0x07 FES STATUS | non-zero = on |
| `L` | `rate [avg] [enable]` | Idle FES stream settings | 0x07 FES STATUS | rate accepted only if 100, 500, 1000 or 2000; avg accepted only if 1, 2, 4 or 8; enable only if the next character is `0` or `1`. Otherwise unchanged. |

### 2.3 Details

**`C` (lines 962-975)**
- `line_us` is the full line period, trace + retrace, in microseconds. Line rate in Hz = 1,000,000 / line_us. 2000 µs = 500 Hz; 5000000 µs = 0.2 Hz; default 50000 µs = 20 Hz.
- ADC prescaler mapping: value ≤ 16 → 16; ≤ 32 → 32; ≤ 64 → 64; otherwise 128.
- ADC averaging mapping: value ≥ 4 → 4; ≥ 2 → 2; otherwise 1.
- If both `presc` and `avg` are 0 or missing, the ADC settings are not changed.
- Defaults at power-up: nx 128, ny 128, line_us 50000, prescaler 32, averaging 1, retrace off, phase advance 0, scan mode 0, M 512. Note that the control software selects scan mode 1 (v1.3) by default and sends `M 1 M` before each scan.

**`M` (lines 1065-1073)**: `M 1 512` selects full-period mode with 512 samples per period. `M 0` selects trace-only mode.

**`S` (lines 987-989)**: sets the scanning flag. The scan runs in the main loop and blocks command processing until it ends. The idle FES stream is paused during the scan.

**`E` (lines 992-997)**: while idle, sets X = 0 and Y = 0 and sends DONE (0, 1). During a scan it stops the scan as soon as it is received; the scan then sets X = 0, Y = 0 and sends DONE (lines sent, 1).

**`L` (lines 1026-1044)**: batch size of the FES stream: 4 samples at 100 Hz, 16 at 500 Hz and 1000 Hz, 32 at 2000 Hz.

**Power-up**: about 20 ms after start, the firmware sends an INFO packet (0x01) without being asked (lines 1082-1094). Idle FES streaming is enabled by default.

---

## 3. Packets from the controller (binary)

### 3.1 Frame format

| Offset | Size | Field | Value |
|---|---|---|---|
| 0 | 1 | Sync 0 | 0xAA |
| 1 | 1 | Sync 1 | 0x55 |
| 2 | 1 | Type | packet type (Section 3.3) |
| 3 | 2 | Length | payload length in bytes, uint16, little endian |
| 5 | Length | Payload | see packet description |
| 5 + Length | 2 | CRC | CRC-16, uint16, little endian |

Total packet size = Length + 7.

- **Endianness:** all multi-byte integers are little endian (least significant byte first).
- **CRC:** CRC-16/CCITT-FALSE, polynomial 0x1021, initial value 0xFFFF, no reflection, no final XOR. It is computed over the type byte, the two length bytes and the payload (Length + 3 bytes), not over the sync bytes. Check value: CRC of ASCII `123456789` = 0x29B1.
- **Receiver rule used by the control software:** search for `AA 55`; read type and length; if length > 400, discard the sync and continue; wait for the whole packet; if the CRC matches, deliver the payload; if not, discard the sync and continue searching. A payload of a valid packet can itself contain `AA 55`, so do not resynchronise inside a packet whose CRC is valid.

### 3.2 10-bit sample packing

Scan and FES samples are 10-bit values (0 to 1023). Four samples are packed into 5 bytes:

| Byte | Content |
|---|---|
| 0 | bits 0-7 of sample 0 |
| 1 | bits 0-7 of sample 1 |
| 2 | bits 0-7 of sample 2 |
| 3 | bits 0-7 of sample 3 |
| 4 | bits 0-1: bits 8-9 of sample 0; bits 2-3: bits 8-9 of sample 1; bits 4-5: bits 8-9 of sample 2; bits 6-7: bits 8-9 of sample 3 |

Number of packed bytes = samples × 5 / 4. The number of samples is always a multiple of 4.

Decoding, for group g (bytes b0..b3, m):
```
s0 = b0 | ((m      ) & 3) << 8
s1 = b1 | ((m >> 2 ) & 3) << 8
s2 = b2 | ((m >> 4 ) & 3) << 8
s3 = b3 | ((m >> 6 ) & 3) << 8
```

The control software displays volts as `counts × 5 / 1023`.

### 3.3 Packet types

| Type | Name | Sent when | Payload length |
|---|---|---|---|
| 0x01 | INFO | at start-up, and in reply to `V` | 23 |
| 0x02 | ACK | in reply to `C`, `M`, `R`, `D` | 13 |
| 0x03 | LINE | after each trace line in v1.2 mode | 8 + nx × 5 / 4 |
| 0x04 | DONE | at the end of a scan, or in reply to `E` while idle | 3 |
| 0x05 | legacy FES | not sent by firmware v1.3 (the control software can decode it for older firmware) | – |
| 0x06 | FES STREAM | periodically while idle and the idle stream is enabled | 14 + count × 5 / 4 |
| 0x07 | FES STATUS | in reply to `F` and `L` | 5 |
| 0x08 | RETRACE | after each retrace in v1.2 mode if retrace capture is on | 8 + nx × 5 / 4 |
| 0x09 | FULL PERIOD | chunks of each line in v1.3 mode | 12 + count × 5 / 4 |
| 0x0A | VERSION | in reply to `Q` | 28 |

#### 0x01 INFO
| Offset | Size | Field |
|---|---|---|
| 0 | 1 | firmware major = 1 |
| 1 | 1 | firmware minor = 3 |
| 2 | 2 | baud rate in kHz = 1000 (uint16) |
| 4 | 19 | ASCII `Stromlingo_FastSine` (no terminating zero) |

Example (hex): `aa 55 01 17 00 01 03 e8 03 53 74 72 6f 6d 6c 69 6e 67 6f 5f 46 61 73 74 53 69 6e 65 cc 26`

#### 0x0A VERSION
| Offset | Size | Field |
|---|---|---|
| 0 | 1 | firmware major = 1 |
| 1 | 1 | firmware minor = 3 |
| 2 | 26 | ASCII `Stromlingo_FastSine 2027.1` |

Example (hex): `aa 55 0a 1c 00 01 03 53 74 72 6f 6d 6c 69 6e 67 6f 5f 46 61 73 74 53 69 6e 65 20 32 30 32 37 2e 31 93 5c`

Firmware without the version query ignores `Q` and sends nothing.

#### 0x02 ACK
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | nx |
| 2 | 2 | ny |
| 4 | 4 | line period in µs (uint32) |
| 8 | 1 | ADC prescaler (16, 32, 64, 128) |
| 9 | 1 | ADC averaging (1, 2, 4) |
| 10 | 1 | scan mode (0 = v1.2, 1 = v1.3) |
| 11 | 2 | samples per period M |

The ACK reports the values actually in use after clamping. It does not report the retrace flag or the phase advance (**verify**: there is no read-back for `R` and `D`).

Example, after `M 1 512` and `C 128 128 50000 32 1`: `aa 55 02 0d 00 80 00 80 00 50 c3 00 00 20 01 01 00 02 13 a2`

#### 0x03 LINE (v1.2 trace-only mode)
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | line index y (0 .. ny-1) |
| 2 | 2 | nx |
| 4 | 4 | measured full line period in µs (uint32) |
| 8 | nx × 5 / 4 | nx packed 10-bit trace samples, left to right (x = 0 .. nx-1) |

Measured period: for y > 0, the time from the start of the previous line to the start of this line; for y = 0, twice the measured trace time.

#### 0x08 RETRACE (v1.2 mode, retrace capture on)
Same layout as LINE. Samples are stored in spatial order (index k = 0 .. nx-1), although the retrace moves from nx-1 down to 0. It is sent after the LINE packet of the same line.

#### 0x09 FULL PERIOD (v1.3 mode)
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | line index y |
| 2 | 2 | M, samples per full period |
| 4 | 2 | offset of the first sample of this chunk within the period |
| 6 | 2 | count, samples in this chunk (≤ 256, multiple of 4) |
| 8 | 4 | measured period in µs (uint32) |
| 12 | count × 5 / 4 | packed 10-bit samples in time order over the full sine period |

A line is sent in ceil(M / 256) chunks with offsets 0, 256, 512, 768. The samples cover the forward and backward halves of the sine; the control software finds the turnaround phase and cuts trace and retrace images. Before line 0, the firmware runs one silent warm-up period that is not transmitted.

#### 0x04 DONE
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | lines sent |
| 2 | 1 | reason: 0 = frame complete, 1 = stopped |

At the end of a scan the firmware sets X = 0, Y = 0 before sending DONE.

Examples: frame of 128 lines complete `aa 55 04 03 00 80 00 00 39 dd`; `E` while idle `aa 55 04 03 00 00 00 01 42 f6`.

Counting of "lines sent" after a stop differs slightly between modes: in v1.2 mode a line is counted once its trace packet has been sent (a stop during the retrace still counts that line); in v1.3 mode a line is counted only if all its chunks were sent (**verify** for applications that rely on the count).

#### 0x06 FES STREAM (idle)
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | sequence number |
| 2 | 2 | rate in Hz |
| 4 | 1 | sample count in this packet |
| 5 | 1 | averaging |
| 6 | 1 | X DAC value |
| 7 | 1 | Y DAC value |
| 8 | 4 | `micros()` of the first sample (uint32) |
| 12 | 2 | cumulative dropped samples |
| 14 | count × 5 / 4 | packed 10-bit FES samples |

X and Y outputs are never changed while streaming. If the transmitter is busy, a batch is dropped and counted instead of blocking. The control software checks: count 4..32, multiple of 4, payload length = 14 + count × 5 / 4, rate ≠ 0.

#### 0x07 FES STATUS
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | rate in Hz |
| 2 | 1 | averaging |
| 3 | 1 | stream enabled (0/1) |
| 4 | 1 | batch size |

Example, default: `aa 55 07 05 00 e8 03 01 01 10 4c 3b`

---

## 4. Handshake and typical sequences

### 4.1 Connect and identify
1. Open the port at 1,000,000 baud, 8N1.
2. Wait for the reset (the control software waits 1600 ms). An unsolicited INFO packet may arrive.
3. Send `V\n`. Expect 0x01 INFO with name `Stromlingo_FastSine`.
4. Send `Q\n` (the control software sends it 60 ms after INFO). Expect 0x0A VERSION with `Stromlingo_FastSine 2027.1`. No reply means firmware without the version query.
5. The control software then enables the idle FES stream with `L <rate> <avg> 1`.

### 4.2 Scan in v1.3 full-period mode (control software sequence)
1. `M 1 <M>\n` → ACK
2. `C <nx> <ny> <line_us> <presc> <avg>\n` → ACK; check the values.
3. `S\n` → FULL PERIOD packets (0x09) → DONE (0x04).

### 4.3 Scan in v1.2 trace-only mode
1. `M 0\n` → ACK
2. `R 0\n` or `R 1\n` → ACK
3. `D <us>\n` → ACK
4. `C ...\n` → ACK
5. `S\n` → LINE (0x03), and RETRACE (0x08) if enabled → DONE (0x04).

### 4.4 Stop
Send `E` (or `E\n`) → DONE with reason 1.

---

## 5. Timing

| Item | Value |
|---|---|
| Start-up INFO | about 20 ms after start |
| Reset to origin at scan start | X = 0, Y = 0, then 500 µs delay |
| Byte time at 1,000,000 baud | 10 µs per byte |
| ADC conversion time (firmware values) | prescaler 16: 14 µs; 32: 27 µs; 64: 54 µs; 128: 108 µs, multiplied by averaging |
| Line packets | transmitted in the background during the retrace (v1.2) |
| Scan duration | about ny × line period, plus one warm-up period in v1.3 mode; longer if the ADC or UART limits the rate |

The UI label for prescaler 32 says 26 µs, while the firmware uses 27 µs for prescaler 32 (**verify**; not relevant for protocol decoding).

---

## 6. Error cases and undefined behaviour

| Situation | Firmware behaviour |
|---|---|
| Unknown command | ignored, no reply |
| Argument out of range (`C`, `M`, `L`) | previous value kept; ACK or FES STATUS reports the value in use |
| Argument too large (`D`, `X`, `Y`) | limited to the maximum |
| Command longer than 47 characters | extra characters discarded |
| Bytes lost in the receive buffer | possible if more than 31 bytes arrive before they are processed (**verify** under load) |
| Command sent during a scan | discarded, except `E`/`e`, which stops the scan |
| Corrupted packet at the host | CRC mismatch; discard and resynchronise |
| Host disconnects | not detected by the firmware; a running scan continues to the end of the frame, then X = 0, Y = 0 (**verify** on the instrument) |
| Error reply | none; the firmware has no error packet |

---

## 7. Safety notes for direct control

- There is no Z or approach command. Approach and focus are manual.
- `S` starts scanner motion. Ask the person to confirm the probe and sample state first.
- `X` and `Y` move the scanner while idle. Tell the person before using them.
- On any serial error, stop sending commands and report to the person. Do not restart a scan automatically.
