# USB recording (DSP firmware v0.10)

The micro-USB socket belongs to the RT1052. With DSP v0.10 the pedal shows up there as a sound card for recording: **OpenGE150 Audio**, 2 channels, 24 bit, 48 kHz.
It is class compliant (USB Audio Class 1.0, full speed), so Windows, macOS and Linux bring the driver. The editor and MIDI stay on the USB-B socket.

- What is recorded: exactly what the pedal plays (amp, cab, effects, looper, drums), without the MASTER knob. The tuner mutes it.
- Recording only. Playing back from the computer through the pedal is not built yet.
- Set the project in the DAW to 48 kHz. On Windows choose WASAPI, or ASIO4ALL when the DAW needs ASIO.
- The pedal's clock leads (asynchronous endpoint); a packet per millisecond holds 47 to 49 frames, nothing is dropped or repeated.
- Id 1209:0002 is one of the shared test ids of pid.codes. It must be replaced before devices or firmware are given to others.

Source: `firmware/src/usbaudio.c`; test with a simulated controller and computer: `firmware/tests/usbaudio_test.c`.
