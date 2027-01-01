#pragma once
/* Hiss filter at the input, before the gate and the amp. The noise of the input is nearly white (measured on the device, see README), so a fixed filter
 * cannot remove it without dulling the guitar. The signal is split into five bands; a band is turned down only while it holds nothing but noise. */
#define HISS_BANDS 5
void hiss_reset(void);
void hiss_process(const float *in, float *out, int n, int on);   /* audio context, n = 32; without "on" the signal passes bit-identical once all bands are open again */
#define HISS_THR 9
void hiss_config(unsigned strength, int threshold_db);            /* main context; strength 0 = off, 50 = 20 dB, 100 = 40 dB quieter; threshold -9 .. +9 dB: higher takes more for noise */
