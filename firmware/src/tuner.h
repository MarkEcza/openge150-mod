#pragma once
/* Stimmgeraet: Tonhoehenerkennung (NSDF nach McLeod) auf dem 4:1-dezimierten Eingang (12 kHz). */
void tuner_set(int on);                          /* main context; 0 off, 1 tuner, 2 only listening (learning screens): the output stays on */
int  tuner_active(void);                         /* audio context: 1 = Ausgang stumm, 2 = nur mithoeren */
void tuner_feed(const float *in, int n);         /* audio context, n Eingangssamples (48 kHz), n % 4 == 0 */
/* main context: Frequenz in 0,1 Hz (0 = kein Ton) und Sicherheit 0..127 */
void tuner_pitch(unsigned *hz10, unsigned *conf);
