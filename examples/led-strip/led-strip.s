/* led strip: the place in the level meter, 0x8c0d8970. There stands the load of the meter's switch into P1, right before
 * the meter reads it; the meter comes there once in 20 audio blocks, with its own frame and argument space, and holds
 * nothing in the registers a call may change. So this calls led_strip_meter_tick, which answers what P1 is to hold: the address of the
 * switch, as the firmware had it, or while a last wave runs, that of a byte that is 0.
 */
.text
.align 2
.global op1f_led_strip_meter
.type op1f_led_strip_meter, STT_FUNC
op1f_led_strip_meter:
    [--SP] = RETS;
    SP += -12;
    CALL led_strip_meter_tick;
    SP += 12;
    RETS = [SP++];
    P1 = R0;
    RTS;
.size op1f_led_strip_meter, .-op1f_led_strip_meter
