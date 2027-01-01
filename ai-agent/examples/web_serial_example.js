// Strømlingo DIY AFM - minimal Web Serial example for Strømlingo FastSine firmware v1.3
// Strømlinet Nano - https://www.stromlinet-nano.com/
//
// What it does:
//   1. Opens the serial port at 1,000,000 baud, 8N1 (browser asks the user to choose the port).
//   2. Waits 1600 ms for the Arduino Nano reset (same delay as Strømlingo FastSine 2027.1.1).
//   3. Sends "V" (ID handshake) and prints the 0x01 INFO packet.
//   4. Sends "Q" (version query) and prints the 0x0A VERSION packet.
//   5. Prints every further packet it receives (for example the idle FES stream, 0x06).
//
// It does NOT start a scan or move the scanner.
//
// How to run: serve this file and an HTML page from a local web server or open a page that loads it
// as a module, and call connectStromlingo() from a button click (Web Serial requires a user gesture).
// Use desktop Google Chrome or Microsoft Edge. Close Strømlingo FastSine 2027.1.1 first, because only
// one program can use the serial port at a time.
//
// Protocol (see ../SERIAL_PROTOCOL.md, relative to this file):
//   packet = AA 55 | type | length (uint16 LE) | payload | CRC-16 (uint16 LE)
//   CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over type, length and payload.

const BAUD_RATE = 1000000;
const SYNC0 = 0xAA, SYNC1 = 0x55;

// CRC-16/CCITT-FALSE, same implementation as the control software.
export function crc16(bytes, start, len) {
  let crc = 0xFFFF;
  for (let i = 0; i < len; i++) {
    crc ^= (bytes[start + i] << 8);
    for (let b = 0; b < 8; b++) {
      crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
  }
  return crc;
}

// Streaming packet parser, same rules as the control software.
export class PacketParser {
  constructor(onPacket, onCrcError) {
    this.onPacket = onPacket;
    this.onCrcError = onCrcError;
    this.buf = new Uint8Array(1024);
    this.len = 0;
  }
  push(chunk) {
    if (this.len + chunk.length > this.buf.length) {
      const nb = new Uint8Array(Math.max(this.buf.length * 2, this.len + chunk.length));
      nb.set(this.buf.subarray(0, this.len));
      this.buf = nb;
    }
    this.buf.set(chunk, this.len);
    this.len += chunk.length;
    let pos = 0;
    while (pos + 2 <= this.len) {
      if (this.buf[pos] !== SYNC0 || this.buf[pos + 1] !== SYNC1) { pos++; continue; }
      if (pos + 5 > this.len) break;                       // header not complete yet
      const type = this.buf[pos + 2];
      const plen = this.buf[pos + 3] | (this.buf[pos + 4] << 8);
      if (plen > 400) { pos += 2; continue; }              // impossible length: false sync
      const total = 5 + plen + 2;
      if (pos + total > this.len) break;                   // packet not complete yet
      const rxCrc = this.buf[pos + 5 + plen] | (this.buf[pos + 6 + plen] << 8);
      const calcCrc = crc16(this.buf, pos + 2, plen + 3);
      if (rxCrc === calcCrc) {
        this.onPacket(type, this.buf.slice(pos + 5, pos + 5 + plen));
        pos += total;
      } else {
        this.onCrcError();
        pos += 2;
      }
    }
    if (pos > 0) { this.buf.copyWithin(0, pos, this.len); this.len -= pos; }
  }
}

const hex = (bytes) => Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join(" ");
const ascii = (bytes) => new TextDecoder().decode(bytes);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function describePacket(type, p) {
  switch (type) {
    case 0x01: { // INFO: major, minor, baud kHz (uint16 LE), ASCII name
      const baud = p[2] | (p[3] << 8);
      return "INFO: " + ascii(p.subarray(4)) + " v" + p[0] + "." + p[1] + " @ " + baud + "k";
    }
    case 0x0A: // VERSION: major, minor, ASCII release string
      return "VERSION: " + ascii(p.subarray(2)) + " (v" + p[0] + "." + p[1] + ")";
    case 0x02: { // ACK: nx, ny, line_us (uint32), prescaler, averaging, mode, M
      const u32 = (o) => (p[o] | (p[o + 1] << 8) | (p[o + 2] << 16) | (p[o + 3] << 24)) >>> 0;
      return "ACK: nx=" + (p[0] | (p[1] << 8)) + " ny=" + (p[2] | (p[3] << 8)) +
        " line_us=" + u32(4) + " presc=" + p[8] + " avg=" + p[9] + " mode=" + p[10] +
        " M=" + (p[11] | (p[12] << 8));
    }
    case 0x04: // DONE: lines sent, reason (0 complete, 1 stopped)
      return "DONE: lines=" + (p[0] | (p[1] << 8)) + " reason=" + p[2];
    default:
      return "packet type 0x" + type.toString(16).padStart(2, "0") + ", payload " + p.length + " bytes: " + hex(p.subarray(0, 16));
  }
}

export async function connectStromlingo(log = console.log) {
  if (!("serial" in navigator)) throw new Error("Web Serial API not supported. Use desktop Chrome or Edge.");

  const port = await navigator.serial.requestPort();
  await port.open({ baudRate: BAUD_RATE, bufferSize: 65536 }); // 8N1 is the Web Serial default
  log("Serial port opened at " + BAUD_RATE + " baud");

  let firstPacketResolve;
  const firstPacket = new Promise((r) => { firstPacketResolve = r; });
  let count = 0;
  const parser = new PacketParser(
    (type, payload) => {
      count++;
      log("#" + count + " " + describePacket(type, payload));
      if (count === 1) firstPacketResolve();
    },
    () => log("CRC error")
  );

  // Read loop (runs in the background).
  const reader = port.readable.getReader();
  (async () => {
    try {
      while (true) {
        const { value, done } = await reader.read();
        if (done) break;
        if (value) parser.push(value);
      }
    } catch (e) {
      log("Serial read error / connection lost: " + (e.message || e));
    }
  })();

  const writer = port.writable.getWriter();
  const send = (cmd) => writer.write(new TextEncoder().encode(cmd + "\n"));

  // The Nano resets when the port is opened; the control software waits 1600 ms.
  await sleep(1600);

  await send("V");                 // ID handshake -> 0x01 INFO
  log("Sent V");
  await Promise.race([firstPacket, sleep(2000)]);
  if (count === 0) log("No packet received yet. Check baud rate, driver and firmware.");

  await sleep(60);                 // same delay as the control software
  await send("Q");                 // version query -> 0x0A VERSION
  log("Sent Q");

  return { port, reader, writer, send };
}
