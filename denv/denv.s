/* drum envelope: the routines of ours that the firmware's own code runs. No instruction of the firmware stands here.
 *
 * The drum sampler keeps, for each of a kit's 24 keys, a record of 32 bytes (0x84a03cc8 + slot * 0x300 + key * 32).
 * Two of its words make the key's fade: +0x10, whose low two bits say what the fade does (0 attack, 1 release,
 * 2 both), and +0x18, the one amount the fade has. So a key has an attack or a release of that amount, or both of
 * the same amount, never two of its own. A voice's render works from a copy of its key's record that the audio
 * thread makes for each block (0x11904754), and reads the amount in four places: the attack, the attack again in
 * the voice's first block, the release after the key is let go (in some play modes only), and the fade before the
 * slice's end.
 *
 * A key the owner has set with this pack has a word of ours in denv_keys (slot * 24 + key; denv.cpp keeps them):
 *
 *   bit 31      set: the key is ours (0: the drum sampler as it always is, and every other bit 0)
 *   bit 30      the release begins when the key is let go, in every play mode, and there is no fade before the
 *               slice's end (0: as the drum sampler does it: before the slice's end, and after the let-go only in
 *               the play modes it does that in)
 *   bits 15-29  the attack, the amount's top 15 bits (the drum sampler's amounts have their low 16 bits 0)
 *   bits 0-14   the release, the same way
 *
 * At the top of the render (denv_enter) we find the key the voice plays and keep its word in denv_cur for the
 * other places of the same render. For a key of ours we set the copy's fade to both, of the amount of the key's
 * release: the fade before the end and the release after the let-go take that, as they would. The attack
 * (denv_attack) takes the key's own attack instead. The voice's start (denv_start) makes its envelope begin at
 * full level when the attack is too small to be heard, as the drum sampler does for its one amount, but from the
 * key's attack, and so does the render's first block of the voice (denv_first), which works that out again.
 * denv_tail leaves out the fade before the end and denv_gate asks for the release after the let-go in every play
 * mode, for a key that releases from the let-go.
 *
 * Each place is eight bytes that the loader makes a jump to ours (denv/profile.json, denv_table.s). Ours does what
 * the place did, then goes on behind it, through a register the firmware loads again before it reads it (each
 * routine says which). They run on the audio thread (the start on the key thread too): a few cycles, no call, no
 * stack.
 */
.text
.align 2

/* In the start method of a voice, handed the key's record. P0 the record, P1 the voice, R0 0, R1 the amount
 * shifted right by 25, CC set when that is 0: the voice then begins at full level. Behind the place the firmware
 * picks R2 (full) or R0 (0) by CC and stores it. R1, R2, R3 and P2 are free here (P2 is not used again; R1 and R3
 * not read again). */
.global denv_start
.type denv_start, STT_FUNC
denv_start:
    R2 = P0;
    R3.H = 0x84a0;
    R3.L = 0x3cc8;
    R2 = R2 - R3;                       /* how far into the records */
    R3 = 0x1800 (Z);                    /* eight slots of 24 keys of 32 bytes */
    CC = R2 < R3 (IU);
    IF !CC JUMP denv_start_back;        /* not a key's record: as the firmware does */
    R2 >>= 3;                           /* slot * 24 + key, times 4 */
    R3.H = denv_keys;
    R3.L = denv_keys;
    R2 = R2 + R3;
    P2 = R2;
    R2 = [P2];
    CC = R2 < 0;
    IF !CC JUMP denv_start_back;        /* not ours */
    R1 = R2 << 2;
    R1 >>= 26;                          /* the attack shifted right by 9, as the firmware shifts the amount */
denv_start_back:
    CC = R1 == 0;
    R2.H = 0x7fff;
    R2.L = 0xffff;                      /* what the place loads: the full level */
    P2.H = 0x8f01;
    P2.L = 0x36c2;
    JUMP (P2);
.size denv_start, .-denv_start

/* Near the top of the render. R0 the voice (also in R7), R1 the output, R2 the copy of the key's record, P1 the
 * voice. The place moves R2 to P4 and R1 to P5, sets R5 to 1 and loads the voice's kit object into R0. Behind it
 * every register but those, R7, FP and SP is loaded again before it is read: R1 to R4, R6 and P0 to P3 are free. */
.global denv_enter
.type denv_enter, STT_FUNC
denv_enter:
    R0 = [P1 + 0x4];
    R5 = 1;
    P5 = R1;
    P4 = R2;                            /* what the place does (in another order) */
    R6 = 0;                             /* the word of the voice's key: none */
    P0.H = 0x84a0;
    P0.L = 0x3c64;                      /* the drum's eight voices */
    P1.H = 0x1190;
    P1.L = 0x3560;                      /* the key each of them plays */
    R3 = 8;
denv_enter_find:
    R1 = [P0++];
    R2 = [P1++];
    CC = R1 == R7;
    IF CC JUMP denv_enter_found;
    R3 += -1;
    CC = R3 == 0;
    IF !CC JUMP denv_enter_find;
    JUMP denv_enter_back;               /* not one of the drum's voices */
denv_enter_found:
    R1 = 24;
    CC = R2 < R1 (IU);
    IF !CC JUMP denv_enter_back;
    P0.H = 0x84a0;
    P0.L = 0x1528;
    R1 = [P0];                          /* the drum slot the voices were built for */
    R3 = 8;
    CC = R1 < R3 (IU);
    IF !CC JUMP denv_enter_back;
    R4 = R1 << 4;
    R1 <<= 3;
    R1 = R1 + R4;
    R1 = R1 + R2;                       /* slot * 24 + key */
    R1 <<= 2;
    R3.H = denv_keys;
    R3.L = denv_keys;
    R1 = R1 + R3;
    P0 = R1;
    R6 = [P0];
    CC = R6 < 0;
    IF !CC JUMP denv_enter_back;        /* not ours: the copy as it is */
    R1 = [P4 + 0x10];
    BITSET (R1, 1);
    BITCLR (R1, 0);                     /* the fade: both */
    [P4 + 0x10] = R1;
    R1 = R6 << 17;
    R1 >>= 1;                           /* the release, as an amount */
    [P4 + 0x18] = R1;
denv_enter_back:
    P0.H = denv_cur;
    P0.L = denv_cur;
    [P0] = R6;
    P1.H = 0x8f01;
    P1.L = 0x38da;
    JUMP (P1);
.size denv_enter, .-denv_enter

/* In the render, the fade before the slice's end. R0 0, R1 not 0 when the fade has a release. The place takes the
 * amount into R0 when R1 is not 0, then loads R1 from the frame. R3 and P0 are free (both written before they are
 * read again). */
.global denv_tail
.type denv_tail, STT_FUNC
denv_tail:
    CC = R1 == 0;
    IF CC JUMP denv_tail_back;
    P0.H = denv_cur;
    P0.L = denv_cur;
    R3 = [P0];
    R3 >>= 30;
    CC = R3 == 3;
    IF CC JUMP denv_tail_back;          /* ours, releasing from the let-go: no fade before the end */
    R0 = [P4 + 0x18];
denv_tail_back:
    R1 = [FP - 0x54];
    P0.H = 0x8f01;
    P0.L = 0x3a2c;
    JUMP (P0);
.size denv_tail, .-denv_tail

/* In the render, before it works out whether the voice releases because its key was let go. The place sets R1 to
 * 0 and loads P1 with the voice from the frame; behind it the render asks only in some play modes, at 0x8f013abc.
 * R0 and P0 are free (R0 written before it is read, P0 not read before a call and its own load). */
.global denv_gate
.type denv_gate, STT_FUNC
denv_gate:
    R1 = 0;
    P1 = [SP + 0x38];                   /* what the place does */
    P0.H = denv_cur;
    P0.L = denv_cur;
    R0 = [P0];
    R0 >>= 30;
    CC = R0 == 3;
    IF CC JUMP denv_gate_ask;           /* ours, releasing from the let-go: ask, whatever the play mode */
    P0.H = 0x8f01;
    P0.L = 0x3aaa;
    JUMP (P0);
denv_gate_ask:
    P0.H = 0x8f01;
    P0.L = 0x3abc;
    JUMP (P0);
.size denv_gate, .-denv_gate

/* In the render, the attack. R0 the amount from the copy (for a key of ours, its release). The place loads R1 with
 * the smallest attack; behind it the render takes the larger of R0 and R1 (0x8f013adc), then works from R0 at
 * 0x8f013ae0, which it also goes to with R0 0 when the fade has no attack. R1 and P1 are free (R1 loaded again at
 * 0x8f013ae0, P1 not read before a call and its own load). */
.global denv_attack
.type denv_attack, STT_FUNC
denv_attack:
    P1.H = denv_cur;
    P1.L = denv_cur;
    R1 = [P1];
    CC = R1 < 0;
    IF !CC JUMP denv_attack_least;      /* not ours: as the firmware does */
    R1 <<= 2;
    R1 >>= 17;                          /* the attack */
    R0 = R1 << 16;
    CC = R0 == 0;
    IF CC JUMP denv_attack_none;        /* none: as for a fade without attack */
denv_attack_least:
    R1.H = 0x0147;
    R1.L = 0xae14;                      /* what the place loads: the smallest attack */
    P1.H = 0x8f01;
    P1.L = 0x3adc;
    JUMP (P1);
denv_attack_none:
    P1.H = 0x8f01;
    P1.L = 0x3ae0;
    JUMP (P1);
.size denv_attack, .-denv_attack

/* In the render's first block of a voice (while the voice's byte +0x34 is set): the same attack, worked out again
 * to say whether the voice's envelope begins at full level (no attack to be heard) or at 0. As at denv_attack: R0
 * the amount from the copy, the place loads R1 with the smallest attack, behind it the larger of R0 and R1
 * (0x8f0147bc), then the work from R0 (0x8f0147c0), which the render also goes to with R0 0 when the fade has no
 * attack. R1 and P1 are free (R1 loaded again at 0x8f0147c0, P1 not read again in this path). */
.global denv_first
.type denv_first, STT_FUNC
denv_first:
    P1.H = denv_cur;
    P1.L = denv_cur;
    R1 = [P1];
    CC = R1 < 0;
    IF !CC JUMP denv_first_least;       /* not ours: as the firmware does */
    R1 <<= 2;
    R1 >>= 17;                          /* the attack */
    R0 = R1 << 16;
    CC = R0 == 0;
    IF CC JUMP denv_first_none;         /* none: as for a fade without attack */
denv_first_least:
    R1.H = 0x0147;
    R1.L = 0xae14;                      /* what the place loads: the smallest attack */
    P1.H = 0x8f01;
    P1.L = 0x47bc;
    JUMP (P1);
denv_first_none:
    P1.H = 0x8f01;
    P1.L = 0x47c0;
    JUMP (P1);
.size denv_first, .-denv_first
