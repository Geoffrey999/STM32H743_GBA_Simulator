/* Sound stub - sound stripped from this H743 port */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sound functions - stripped, these are no-ops */
void soundSetVolume(float unused);
void soundPause(void);
void soundResume(void);
void soundSetSampleRate(long sampleRate);
void soundReset(void);
void soundCleanUp(void);
void soundEvent_u8(int gb_addr, uint32_t addr, uint8_t data);
void soundEvent_u16(uint32_t addr, uint16_t data);
void soundTimerOverflow(int which);
void process_sound_tick_fn(void);
void soundSaveGameMem(uint8_t **data);
void soundReadGameMem(const uint8_t **data, int version);

/* These must be real externs - defined in vba_port.c */
extern int SOUND_CLOCK_TICKS;
extern int soundTicks;

/* system callback */
void systemOnWriteDataToSoundBuffer(int16_t *finalWave, int length);

#ifdef __cplusplus
}
#endif

#endif /* SOUND_H */
