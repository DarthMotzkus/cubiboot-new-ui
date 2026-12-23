#include <gctypes.h>

#include "attr.h"
#include "reloc.h"
#include "time.h"

#include "pad_motor.h"

// A half-second rumble when START is accepted on the pre-boot screen, for a game picked from
// the list and for a disc alike. The stock IPL never rumbles -- no PADControlMotor turned up
// in a search of the seven dumps -- so this talks to the serial interface directly. That costs
// no per-revision address: the registers below belong to the console, not to the IPL.
//
// The IPL's PAD library has every connected controller polled by the hardware, once or more
// per frame, with the command word it left in that port's output buffer. The low two bits of
// that word are the motor: 0 stop, 1 rumble, 2 stop hard. Changing them and asking for the
// buffers to be copied is all the SDK's own PADControlMotor does. The IPL only writes the word
// again when it enables a port -- a controller plugged in -- and that is motor-off anyway.
//
// The controller type is deliberately not consulted. Finding out would mean calling into the
// IPL at an address that differs per revision, where a wrong one hangs the console; a
// controller without a motor just has nothing to do with the bit, and half a second later the
// command is word for word what the IPL was sending before.

#define SI_OUTBUF(chan)     (*(volatile u32 *)(0xCC006400 + (chan) * 12))
#define SI_POLL             (*(volatile u32 *)0xCC006430)
#define SI_SR               (*(volatile u32 *)0xCC006438)

#define SI_POLL_EN(chan)    (0x80u >> (chan))   // this port is being polled
#define SI_SR_WR            0x80000000u         // copy the output buffers to the ports

// The command PADEnable gives a standard controller: 0x0040 on top, the analog mode in bits
// 8-10, the motor in bits 0-1.
#define PAD_CMD_MASK        0xFFFF0000u
#define PAD_CMD_POLL        0x00400000u
#define PAD_CMD_MOTOR_MASK  0x00000003u
#define PAD_CMD_MOTOR_STOP  0x00000000u
#define PAD_CMD_MOTOR_ON    0x00000001u

#define PULSE_MS            500

// Long enough for the hardware to have polled every port once more, at 50 Hz as well.
#define STOP_SETTLE_US      (40 * 1000)

static u8 pulse_chans;      // bit per port whose motor this file switched on
static u64 pulse_start;

// Sets the motor bits of the ports in `chans`, leaving the rest of each command untouched.
// Returns the ports it actually wrote.
static u8 motor_write(u8 chans, u32 motor) {
    u8 written = 0;

    BOOL level = OSDisableInterrupts();
    u32 poll = SI_POLL;
    for (int chan = 0; chan < 4; chan++) {
        if (!(chans & (1 << chan))) continue;

        // Only a port the IPL is polling as a controller. An empty port is not polled, and
        // neither is anything the PAD library did not recognise as a standard controller.
        if (!(poll & SI_POLL_EN(chan))) continue;

        u32 cmd = SI_OUTBUF(chan);
        if ((cmd & PAD_CMD_MASK) != PAD_CMD_POLL) continue;

        SI_OUTBUF(chan) = (cmd & ~PAD_CMD_MOTOR_MASK) | motor;
        written |= 1 << chan;
    }
    if (written) SI_SR = SI_SR_WR;
    OSRestoreInterrupts(level);

    return written;
}

static void pulse_end(void) {
    // A port that was unplugged meanwhile is skipped: it is no longer polled, and plugging
    // a controller back in makes the IPL write a fresh motor-off command.
    motor_write(pulse_chans, PAD_CMD_MOTOR_STOP);
    pulse_chans = 0;
}

void pad_motor_pulse(void) {
    if (pulse_chans) return;

    // Every controller, not just the one that pressed START: the pad the IPL hands the menu
    // (bios_pad) carries no port, and finding out would mean reading the input buffers
    // behind its back.
    pulse_chans = motor_write(0xF, PAD_CMD_MOTOR_ON);
    pulse_start = gettime();
}

void pad_motor_tick(void) {
    if (!pulse_chans) return;
    if (diff_msec(pulse_start, gettime()) < PULSE_MS) return;

    pulse_end();
}

void pad_motor_finish(void) {
    if (!pulse_chans) return;

    // Timed off the timebase rather than counted in frames, so 50 and 60 Hz feel the same.
    while (diff_msec(pulse_start, gettime()) < PULSE_MS);
    pulse_end();

    // The hardware keeps polling with the last command it was given for as long as it is
    // left alone, interrupts or not -- which is why a crashed game rumbles forever. So the
    // stop has to have gone out before anything below tears the console down.
    udelay(STOP_SETTLE_US);
}
