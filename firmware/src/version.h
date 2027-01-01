#pragma once
/* Version der DSP-Firmware (wird alle ~0,5 s als Rahmen E8 maj min 0 an den GD32 gemeldet und im SYSTEM-Menue angezeigt). */
#define OG_RT_MAJOR 0
#if !PINFIND
#define OG_RT_MINOR 15           /* first: tools/make_webfw.py takes this one */
#else
#define OG_RT_MINOR 99           /* pin finder test build */
#endif
