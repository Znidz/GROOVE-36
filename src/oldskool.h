/* Instruments of the old samplers, made from nothing at the start. The same file is used by GROOVE-36 and by X3 Wrapper, so that they sound the same:
 * change one, copy it to the other. The first half is what X3 Wrapper's composer plays; the second half is what GROOVE-36's tracks play. */
#ifndef OLDSKOOL_H
#define OLDSKOOL_H
enum { OS_PIANO, OS_ARP, OS_HOOVER, OS_STAB, OS_REESE, OS_ORGAN, OS_HIT, OS_CHOIR, OS_SIREN, OS_N };
#define OS_MINOR(i) ((i) == OS_STAB || (i) == OS_HIT)               /* these two are a whole minor chord on every note */
void os_init(void);                                                 /* works out the samples, once: about a second on a handheld. Until then they are silent */
void os_note(int inst, int note, float vel, float pan, float secs); /* note: 60 = middle C. vel 0..1. It is let go after secs */
void os_stop(void);                                                 /* everything fades quickly */
void os_render(float *L, float *R, float *delay, float *reverb, int n);
extern float os_level;

/* For a track: its own notes, with an envelope, and no effects. The track's filter, effects and level come after. */
#define OS_BUS 2
typedef struct { float att, dec, sus, rel; } OsEnv;                 /* attack: added per reading; decay, release: multiplied per reading; sustain 0..1 */
void  os_bus_note(int bus, int inst, int note, float vel, float pan, int gate);      /* gate: readings until it is let go */
void  os_bus_off(int bus);                                          /* lets go of everything */
void  os_bus_clear(int bus);                                        /* silence at once */
int   os_bus_render(int bus, float *L, float *R, int n, const OsEnv *e, float bend); /* writes n readings; bend: 1 = none. Returns the notes still sounding */
#endif
