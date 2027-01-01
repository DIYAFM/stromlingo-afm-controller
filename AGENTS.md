# Instructions for AI agents

This repository contains the open-source controller code for the Strømlingo DIY AFM: the Strømlingo FastSine 2027.1.1 browser control software and the Strømlingo FastSine firmware v1.3 for high-speed sinusoidal scanning.

## AI agent documentation

All AI agent documentation is in [ai-agent/](ai-agent/). Start with [ai-agent/AGENT_CONTEXT.md](ai-agent/AGENT_CONTEXT.md).

- [ai-agent/SERIAL_PROTOCOL.md](ai-agent/SERIAL_PROTOCOL.md): byte-level serial commands and response packets.
- [ai-agent/commands.schema.json](ai-agent/commands.schema.json): JSON tool schema with types and limits.
- [ai-agent/OPERATION_WORKFLOWS.md](ai-agent/OPERATION_WORKFLOWS.md): step-by-step operating procedures.
- [ai-agent/examples/web_serial_example.js](ai-agent/examples/web_serial_example.js): Web Serial connection example.

These materials are provided as documentation. Users must supervise the instrument at all times.

## Control software and firmware

- Control software: [html-control/Stromlingo_FastSine_2027.1.1.html](html-control/Stromlingo_FastSine_2027.1.1.html), a single HTML file for desktop Google Chrome or Microsoft Edge.
- Firmware source: [arduino/fastscan/Stromlingo_FastSine_v1.3/](arduino/fastscan/Stromlingo_FastSine_v1.3/).
- Precompiled firmware: [arduino/fastscan/precompiled/](arduino/fastscan/precompiled/), with separate hex files for the new and old bootloaders.

## Serial communication

- Controller: Arduino Nano (ATmega328P), 1,000,000 baud, 8N1.
- Close any other program using the serial port before connecting. Opening the port resets the board; wait approximately 1.6 seconds before sending a command.
- Host commands are ASCII lines terminated by a newline. The controller replies with binary packets containing a CRC-16.
- Send `V\n` for the ID handshake; the controller returns an INFO packet (0x01).
- Send `Q\n` for the version query; the controller returns a VERSION packet (0x0A) containing `Stromlingo_FastSine 2027.1`.

## Safety

The firmware does not reject out-of-range values with an error (it retains previous values, rounds or clamps them), and it does not detect disconnection of the PC. The agent must validate every parameter before sending it and must monitor the connection itself:

- Nx: integer from 4 to 256, and a multiple of 4.
- Ny: integer from 1 to 256.
- Line rate: 0.2 to 500 Hz. Recommended maximum: 15 Hz at 256×256 and 20 Hz at 128×128.
- Turnaround crop: 0 to 20 % (applied by the control software, not a firmware command).

Check the configuration acknowledgement before starting a scan. A person must always supervise the instrument. Obtain the person's confirmation before starting a scan; all physical adjustments, including the approach, are performed by a person, because the firmware has no Z-axis or approach command. If the connection is lost, stop sending commands and do not restart a scan until the person confirms that it is safe. Send `E\n` to stop a scan. Never look directly at the laser beam or its reflections.

## Legacy content

The folders `arduino/legacy-java/`, `arduino/legacy-python/` and `labview/` are old and are not maintained. Use the current FastSine files listed above.
