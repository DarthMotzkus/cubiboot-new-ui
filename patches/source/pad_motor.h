#ifndef PAD_MOTOR_H
#define PAD_MOTOR_H

// A short rumble that confirms START on the pre-boot screen. See pad_motor.c.

// START was accepted and a boot is on its way: start the pulse.
void pad_motor_pulse(void);

// Call once per drawn frame. Ends the pulse when its time is up; costs nothing otherwise.
void pad_motor_tick(void);

// Call first thing in bs2start(). Lets a pulse that is still running reach its full length,
// then ends it. Every motor is off, and the controllers have been told so, when it returns.
void pad_motor_finish(void);

#endif
