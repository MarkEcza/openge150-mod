#pragma once
/* USB sound card on the micro-USB socket (RT1052 USB1): a class-compliant recording device, 2 channels, 24 bit, 48 kHz, full speed, no driver needed.
 * The pedal's own clock leads (asynchronous endpoint): a packet holds 47, 48 or 49 frames, no sample is dropped or repeated. See docs/USB_AUDIO.md. */
void usbaudio_init(void);                                          /* main context, once the audio runs */
void usbaudio_poll(void);                                          /* main loop: starts the stream again when it got stuck */
void usbaudio_write(const float *l, const float *r, int n, float gain);   /* audio context: what the pedal plays */
int  usbaudio_active(void);                                        /* 1 while a program on the computer records */
