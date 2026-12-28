// led strip: the fourteen lights on the right side of the unit, ten white and, above them, four red.
//
// The fix: when the disk mode opens, the firmware stops the level meter that drives the lights, but never puts them
// out, so they stay as the last sound left them. led_strip_disk_opens stands where the firmware stops the meter, and
// puts them out too. This serves both ways in, MTP and the drive.
//
// The sign: while the disk mode is open, the lowest red light beats twice a second and the white one under it once a
// second, in step. When the unit receives, each beat of the red light runs on up the red ones; when the unit sends,
// each beat of the white one runs on down the white ones. The two never share a light. A beat runs on if something
// went by during the beat before it: so a wave always starts and ends whole, and stops after one quiet beat.
// The mode opens and closes with one wave of each, over what was lit before, which fades. The red light then rests for
// one beat, until its wave is gone: it would look like a second wave cut short. After the last one the lights stay out, and the pack leaves them to
// the firmware's meter, which it holds back until then.
//
// The time is the level meter's own: led_strip_meter_tick stands in the meter, which the audio thread calls all the while,
// so the lights go on where the display stands still, as it does while USB connects.
//
// What goes by in MTP is seen at the firmware's own functions that read and write a file for the computer: their addresses
// stand in a table, and ours stand there now. Each marks the time and calls on. In the drive mode the computer works on
// the disk's sectors, and the pack stays off that way: the two lights beat, and no wave runs but the first and the last.

#include "build_m1_card.h"   // OP1F_NAMED
#include "wave.h"

typedef unsigned int u32;
typedef unsigned char u8;

enum { LIGHTS = 14, WHITE_TOP = 9, WHITES = 10, RED_LOW = 10, REDS = 4 };
// A beat is 1 << 24. The meter has its turn every 20 blocks of 64 frames, 29.025 ms: that much of a white beat of one
// second. The red beat is the same count doubled. A wave is as long as its lights are many.
enum { BEAT_TICK = 486958, WHITE_LAG = (1 << 24) / WHITES, RED_LAG = (1 << 24) / REDS };
enum { LAST_BEAT = (1 << 24) + (WHITES - 1) * WHITE_LAG };        // when the last light of a white wave is dark again

// The lights, in OS 1.7.3.
#define METER_SWITCH ((void (*)(int))0x8d5143f0u)              // 1: the level meter runs, 0: it stands still
#define METER_RUNS   (*(volatile u8*)0x84026dc9u)
#define LIGHTS_NOW   (*(volatile unsigned short*)0x8401e076u)  // what the meter sent last; the same is not sent twice
#define BRIGHTNESS   (*(volatile u8*)0x8401e070u)              // of the meter's lights
#define KEYBOARD     ((void*)0x8497d844u)                      // the link to the keyboard's controller, which has the lights
#define SEND         ((void (*)(void*, void*, int))0x11a00c6eu)
enum { UNKNOWN = 0xffff };                                     // no row of lights: the meter sends whatever comes next

// The firmware's functions that ours stand before, on the MTP side.
typedef int (*Mover)(u32, u32, u32);
#define MTP_READ    ((Mover)0x8fcbd648u)                       // (buffer, bytes, file)
#define MTP_WRITE   ((Mover)0x8fcbd6b0u)

enum { AWAY = 0, OPEN = 1, LEAVES = 2 };
static volatile u32 state;                                     // OPEN is set where the disk mode opens, the rest by led_strip_meter_tick
static const u8 STANDS_STILL = 0;                              // what the meter reads for its switch while a last wave runs
static u8 fading[LIGHTS];                                      // the lights of before, going out under the waves
static volatile u32 greeted;                                   // the red light has had its rest
static volatile u32 beat;                                      // the white beat: whole beats in the top byte
static volatile u32 waves_red, waves_white;                    // bit 0: this beat runs on; bit 1: the beat before it did

// One for each way: `seen` is set when something goes by, cleared when a beat has taken it; `busy` while a call lasts.
struct Way { volatile u32 seen, busy; };
static Way receives, sends;

struct Message { u8 bytes[20]; };
static Message next;                                           // the audio thread's: it alone sends

static int move(Way* way, Mover on, u32 a, u32 b, u32 c) {
    way->busy = 1;
    way->seen = 1;
    int answer = on(a, b, c);
    way->seen = 1;
    way->busy = 0;
    return answer;
}

extern "C" int led_strip_mtp_read(u32 a, u32 b, u32 c) OP1F_NAMED("led_strip_mtp_read");
extern "C" int led_strip_mtp_read(u32 a, u32 b, u32 c) { return move(&sends, MTP_READ, a, b, c); }
extern "C" int led_strip_mtp_write(u32 a, u32 b, u32 c) OP1F_NAMED("led_strip_mtp_write");
extern "C" int led_strip_mtp_write(u32 a, u32 b, u32 c) { return move(&receives, MTP_WRITE, a, b, c); }

// At a new beat: whether it runs on.
static u32 taken(Way* way) {
    u32 yes = way->seen | way->busy;
    way->seen = 0;
    return yes;
}

static u32 light(u32 now, u32 lag, u32 waves) {
    u32 then = now - lag;
    u32 before = ((now >> 24) - (then >> 24)) & 1u;            // this light is still in the beat before
    return (waves >> before) & 1u ? BEAT[(then >> 16) & 255u] : 0u;
}

// `red_stays`, `white_stays`: 1 while that light beats whether its wave runs or not.
static void set_lights(Message* m, u32 white, u32 red_waves, u32 white_waves, u32 red_stays, u32 white_stays) {
    u32 red = white << 1;
    m->bytes[2] = 0x40;                                        // lights
    m->bytes[3] = LIGHTS + 1;                                  // bytes that follow
    m->bytes[4] = 2;                                           // the row, one byte a light, the lowest first
    u8* row = m->bytes + 5;
    row[RED_LOW] = (u8)light(red, 0, red_waves | red_stays);
    row[WHITE_TOP] = (u8)light(white, 0, white_waves | white_stays);
    u32 lag = 0;
    for (int i = 1; i < REDS; i++) {
        lag += (u32)RED_LAG;
        row[RED_LOW + i] = (u8)light(red, lag, red_waves);
    }
    lag = 0;
    for (int i = 1; i < WHITES; i++) {
        lag += (u32)WHITE_LAG;
        row[WHITE_TOP - i] = (u8)light(white, lag, white_waves);
    }
}

static void send_lights(Message* m) {
    LIGHTS_NOW = UNKNOWN;
    SEND(KEYBOARD, m->bytes, 0);
}

extern "C" void led_strip_disk_opens(int) OP1F_NAMED("led_strip_disk_opens");
extern "C" void led_strip_disk_opens(int) {
    METER_SWITCH(0);
    u32 was = state, row = LIGHTS_NOW;
    state = AWAY;                                              // from here the audio thread leaves all this alone
    if (row == (u32)UNKNOWN) row = 0;
    for (int i = 0; i < LIGHTS; i++) {
        if (was != (u32)AWAY) fading[i] = next.bytes[5 + i];   // opened again under the last waves
        else fading[i] = (row >> i) & 1u ? BRIGHTNESS : (u8)0;
    }
    beat = 0;
    greeted = 0;
    waves_red = 1;                                             // the first beats run on
    waves_white = 1;
    receives.seen = 0;
    sends.seen = 0;
    state = OPEN;
}

// On the audio thread, in the meter's turn, before it looks whether it may run. Answers where the meter is to look.
extern "C" const volatile u8* led_strip_meter_tick(void) OP1F_NAMED("led_strip_meter_tick");
extern "C" const volatile u8* led_strip_meter_tick(void) {
    const volatile u8* own = &METER_RUNS;
    u32 is = state;
    if (is == (u32)AWAY) return own;
    if (is == (u32)OPEN && METER_RUNS) {                       // closed: the last beats start at once, and run on
        for (int i = 0; i < LIGHTS; i++) fading[i] = next.bytes[5 + i];
        beat = 0;
        waves_red = 1;
        waves_white = 1;
        state = is = LEAVES;
    }
    u32 was = beat, now = was + (u32)BEAT_TICK;
    beat = now;
    if (is == (u32)LEAVES && (!METER_RUNS || now >= (u32)LAST_BEAT)) {   // help took the lights, or it is over
        state = AWAY;
        LIGHTS_NOW = UNKNOWN;                                  // whoever comes next sends the whole row
        return own;
    }
    u32 stays = is == (u32)OPEN;
    if ((was ^ now) >> 23) waves_red = waves_red << 1 | (stays ? taken(&receives) : 0u);
    if ((was ^ now) >> 24) {
        waves_white = waves_white << 1 | (stays ? taken(&sends) : 0u);
        greeted = 1;
    }
    set_lights(&next, now, waves_red, waves_white, stays & greeted, stays);
    for (int i = 0; i < LIGHTS; i++) {
        u32 old = (u32)fading[i] * 13u >> 4;                   // from full to nothing seen in a third of a second
        fading[i] = (u8)old;
        if (next.bytes[5 + i] < old) next.bytes[5 + i] = (u8)old;
    }
    send_lights(&next);
    return stays ? own : &STANDS_STILL;
}
