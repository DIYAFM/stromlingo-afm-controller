# AI agent control: Strømlingo DIY AFM

Strømlinet Nano · https://www.stromlinet-nano.com/ · Firmware and control software: [repository overview](../README.md)

Version 2027.1.1 · January 2027

## What this folder is

This folder is a context pack for customers who want to use their own AI agent (for example Claude, ChatGPT, Cursor or a similar assistant) with the Strømlingo DIY AFM.

It gives the AI agent everything it needs to help operate the instrument safely:

- what the instrument is and how it is controlled;
- how to guide a person through the Strømlingo FastSine 2027.1.1 control software, step by step;
- the byte-level serial protocol of the Strømlingo FastSine firmware v1.3, for agents that write their own control code;
- the valid ranges of all scan parameters;
- the safety rules, including which steps only a person may do;
- how to read the signals and packets, and how to troubleshoot common problems, including USB driver and serial port problems.

All commands, packet layouts, values and limits in this pack were taken from the firmware source code ([`arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino`](../arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino)), the control software ([`html-control/Stromlingo_FastSine_2027.1.1.html`](../html-control/Stromlingo_FastSine_2027.1.1.html)) and the *Strømlingo DIY AFM User Manual 2027* (version 2027.1). Where something is not defined in these sources, it is marked **TBD**. Points that could not be settled from the code alone are marked **verify**.

## Related files in this repository

The paths below are relative to the repository root.

- Control software: [`html-control/Stromlingo_FastSine_2027.1.1.html`](../html-control/Stromlingo_FastSine_2027.1.1.html). Download this file and open it in desktop Chrome or Edge.
- Firmware source: [`arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino`](../arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino).
- Precompiled firmware: [`arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_newboot.hex`](../arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_newboot.hex) and [`arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_oldboot.hex`](../arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_oldboot.hex).

## Files

| File | Purpose |
|---|---|
| `README.md` | This file: what the pack is and how to give it to an AI agent. |
| [`AGENT_CONTEXT.md`](AGENT_CONTEXT.md) | A single, self-contained system prompt for the AI agent. Start here. |
| [`SERIAL_PROTOCOL.md`](SERIAL_PROTOCOL.md) | Byte-level specification of every command and response packet of the firmware. |
| [`commands.schema.json`](commands.schema.json) | JSON Schema of the operations an agent may use, written as tool definitions with types and limits. |
| [`OPERATION_WORKFLOWS.md`](OPERATION_WORKFLOWS.md) | Numbered procedures: first-time setup and firmware, laser scanning mode, AFM mode, scanning, export, reconnecting. Marks the steps that need human hands. |
| [`examples/web_serial_example.js`](examples/web_serial_example.js) | A small, commented browser (Web Serial) example: connect at 1,000,000 baud, handshake, version query, read packets. |

## How to give this pack to an AI agent

1. **Attach the files.** Upload all files of this folder (including `examples/`) to your AI agent and ask it to read `AGENT_CONTEXT.md` first. This works with agents that accept file attachments.
2. **Or paste the system prompt.** Open `AGENT_CONTEXT.md`, copy its full text, and paste it as the system prompt or as the first message of the conversation. Then attach `SERIAL_PROTOCOL.md` and `commands.schema.json` if the agent will write control code.
3. Tell the agent which route you want:
   - **Guided operation:** the agent tells you, step by step, what to click in Strømlingo FastSine 2027.1.1, and you do it.
   - **Direct serial control:** the agent writes code that talks to the controller over the serial port. Only one program can use the serial port at a time, so close Strømlingo FastSine 2027.1.1 first.

## Human-in-the-loop safety statement

The Strømlingo DIY AFM is a physical instrument with a laser, a fragile optical unit, an AFM cantilever and manual adjustment screws. An AI agent cannot see the instrument, the probe or the sample.

- A person must always be present while the instrument is operated.
- All physical steps are done by a person: switching the power and the stabilizer, turning VCM Z, VCM X and the precision screws, loading the probe, placing the sample, and approaching the sample.
- The firmware has no command for the Z axis and no command for the approach. The approach is done by hand with the precision screws.
- The agent must ask the person to confirm the state of the probe and the sample before any scan is started and before any approach is made.
- If the connection to the controller is lost, the agent stops, reports it, and does not restart a scan until the person confirms that it is safe.
- The agent must keep every parameter within the limits given in this pack.

Please also read the disclaimer and the safety precautions in the *Strømlingo DIY AFM User Manual 2027* (supplied with the instrument; not included in this repository). Never look directly at the laser beam.

## Support

- Website: https://www.stromlinet-nano.com/
- E-mail: service@stromlinet-nano.com
- Firmware and control software: [repository overview](../README.md)
