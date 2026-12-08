// deps: ../../components/qareen/src/core/hb_ir.c
// Host vectors for the NEC IR module. Claim "C15" (IR TRANSMIT) is STUB:
// these tests prove encoding, decoding and the declaration shape only.
// They prove nothing about hardware, and must not be read as doing so.

#include "hb_ir.h"
#include "hb_gate.h"   // test-only: pins HB_IR_EFFECT_VALUE to the real enum
#include <stdio.h>
#include <string.h>

static int s_fail, s_pass;
#define CHECK(cond, name) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("FAIL %s (line %d)\n", name, __LINE__); } \
} while (0)

int main(void)
{
    // --- declaration: the four things a TX module must declare ----------
    const hb_ir_declaration_t *d = hb_ir_declaration();
    CHECK(d != NULL, "C15: declaration exists");
    CHECK(hb_ir_declaration_valid(d), "C15: declaration is valid");
    CHECK(d->perms == HB_PERM_HW_IR, "C15: perms is HB_PERM_HW_IR");
    CHECK(d->needs_scope, "C15: TX needs scope");
    CHECK(strcmp(d->target_kind, "nec:addr+cmd") == 0, "C15: target kind named");
    CHECK(d->effect == (int)HB_EFFECT_IR_TX, "C15: effect is HB_EFFECT_IR_TX");
    CHECK(strcmp(d->recorded_effect, "ir_tx") == 0, "C15: recorded effect named");

    hb_ir_declaration_t bad = *d;
    bad.perms = 0;
    CHECK(!hb_ir_declaration_valid(&bad), "C15: missing perms rejected");
    bad = *d; bad.needs_scope = false;
    CHECK(!hb_ir_declaration_valid(&bad), "C15: scopeless TX rejected");
    bad = *d; bad.target_kind = NULL;
    CHECK(!hb_ir_declaration_valid(&bad), "C15: missing target rejected");
    bad = *d; bad.recorded_effect = "";
    CHECK(!hb_ir_declaration_valid(&bad), "C15: missing recorded effect rejected");
    bad = *d; bad.id = NULL;
    CHECK(!hb_ir_declaration_valid(&bad), "C15: missing id rejected");
    bad = *d; bad.perms |= 0x80000000u;
    CHECK(!hb_ir_declaration_valid(&bad), "C15: extra perms rejected");
    bad = *d; bad.id = "other_tx";
    CHECK(!hb_ir_declaration_valid(&bad), "C15: wrong id rejected");
    bad = *d; bad.target_kind = "nec:anything";
    CHECK(!hb_ir_declaration_valid(&bad), "C15: wrong target kind rejected");
    bad = *d; bad.recorded_effect = "something_else";
    CHECK(!hb_ir_declaration_valid(&bad), "C15: wrong recorded effect rejected");
    CHECK(!hb_ir_declaration_valid(NULL), "C15: NULL declaration rejected");

    // --- target caps ------------------------------------------------------
    hb_ir_target_t t = { .addr = 0x1234, .cmd = 0x56, .repeats = 1 };
    CHECK(hb_ir_target_valid(&t), "target repeats=1 valid");
    t.repeats = 3;
    CHECK(hb_ir_target_valid(&t), "target repeats=3 valid (cap)");
    t.repeats = 0;
    CHECK(!hb_ir_target_valid(&t), "target repeats=0 rejected");
    t.repeats = 4;
    CHECK(!hb_ir_target_valid(&t), "target repeats=4 over cap rejected");
    CHECK(!hb_ir_target_valid(NULL), "NULL target rejected");
    t = (hb_ir_target_t){ .addr = 0x0000, .cmd = 0x00, .repeats = 1 };
    CHECK(hb_ir_target_valid(&t), "addr/cmd zero allowed");
    t = (hb_ir_target_t){ .addr = 0xFFFF, .cmd = 0xFF, .repeats = 1 };
    CHECK(hb_ir_target_valid(&t), "addr/cmd max allowed");

    // --- encode: length and timings ---------------------------------------
    uint32_t buf[HB_IR_MAX_DURATIONS];
    t = (hb_ir_target_t){ .addr = 0x1234, .cmd = 0x56, .repeats = 1 };
    size_t n = hb_ir_encode_nec(&t, buf, sizeof(buf) / sizeof(buf[0]));
    CHECK(n == 67, "encode single frame is 67 durations");
    CHECK(buf[0] == 9000 && buf[1] == 4500, "leader 9000/4500");
    CHECK(buf[66] == 560, "final mark 560");
    // addr_lo = 0x34 = 0b00110100, LSB first: bits 0,0,1,0,1,1,0,0
    CHECK(buf[2] == 560 && buf[3] == 560, "bit0 zero: 560/560");
    CHECK(buf[6] == 560 && buf[7] == 1690, "bit2 one: 560/1690");
    // cmd byte starts at duration 2 + 16*2 = 34; ~cmd at 50.
    CHECK(buf[34] == 560, "cmd byte first mark");

    t.repeats = 3;
    n = hb_ir_encode_nec(&t, buf, sizeof(buf) / sizeof(buf[0]));
    CHECK(n == 67 + 8, "encode repeats=3 adds two repeat codes");
    {
        uint32_t frame_us = 0;
        for (int i = 0; i < 67; i++) frame_us += buf[i];
        CHECK(frame_us + buf[67] == 110000, "first repeat starts 110ms after frame");
    }
    CHECK(buf[68] == 9000 && buf[69] == 2250 && buf[70] == 560,
          "repeat code 9000/2250/560");
    CHECK(buf[71] == 110000 - 11810 && buf[74] == 560,
          "second repeat starts 110ms after first repeat code");

    t.repeats = 1;
    CHECK(hb_ir_encode_nec(&t, buf, 66) == 0, "short buffer rejected");
    CHECK(hb_ir_encode_nec(&t, NULL, 67) == 0, "NULL buffer rejected");
    t.repeats = 9;
    CHECK(hb_ir_encode_nec(&t, buf, sizeof(buf) / sizeof(buf[0])) == 0,
          "over-cap target encodes nothing");

    // --- decode round-trip --------------------------------------------------
    const hb_ir_target_t cases[] = {
        { .addr = 0x1234, .cmd = 0x56, .repeats = 1 },
        { .addr = 0x0000, .cmd = 0x00, .repeats = 2 },
        { .addr = 0xFFFF, .cmd = 0xFF, .repeats = 3 },
        { .addr = 0x00FF, .cmd = 0xA5, .repeats = 1 },
    };
    for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        n = hb_ir_encode_nec(&cases[c], buf, sizeof(buf) / sizeof(buf[0]));
        hb_ir_target_t out = {0, 0, 0};
        CHECK(hb_ir_decode_nec(buf, n, &out), "round-trip decodes");
        CHECK(out.addr == cases[c].addr && out.cmd == cases[c].cmd
              && out.repeats == cases[c].repeats, "round-trip preserves target");
    }

    // tolerance: +/-20% jitter still decodes
    t = (hb_ir_target_t){ .addr = 0x1234, .cmd = 0x56, .repeats = 1 };
    n = hb_ir_encode_nec(&t, buf, sizeof(buf) / sizeof(buf[0]));
    for (size_t i = 0; i < n; i++)
        buf[i] = (i % 2 == 0) ? buf[i] * 6u / 5u : buf[i] * 4u / 5u;
    hb_ir_target_t out = {0, 0, 0};
    CHECK(hb_ir_decode_nec(buf, n, &out) && out.addr == 0x1234 && out.cmd == 0x56,
          "decode tolerates +/-20% jitter");

    // --- decode rejects -----------------------------------------------------
    n = hb_ir_encode_nec(&t, buf, sizeof(buf) / sizeof(buf[0]));
    uint32_t corrupt[HB_IR_MAX_DURATIONS];
    memcpy(corrupt, buf, n * sizeof(uint32_t));
    // flip first bit of ~cmd (duration 51 is its first space)
    corrupt[51] = (corrupt[51] == 1690) ? 560 : 1690;
    CHECK(!hb_ir_decode_nec(corrupt, n, &out), "bad inverse cmd rejected");
    CHECK(!hb_ir_decode_nec(buf, n - 1, &out), "truncated frame rejected");
    CHECK(!hb_ir_decode_nec(buf, 0, &out), "empty buffer rejected");
    CHECK(!hb_ir_decode_nec(NULL, n, &out), "NULL buffer rejected");
    CHECK(!hb_ir_decode_nec(buf, n, NULL), "NULL out rejected");
    memcpy(corrupt, buf, n * sizeof(uint32_t));
    corrupt[0] = 1000;
    CHECK(!hb_ir_decode_nec(corrupt, n, &out), "bad leader rejected");
    memcpy(corrupt, buf, n * sizeof(uint32_t));
    corrupt[3] = 3000;
    CHECK(!hb_ir_decode_nec(corrupt, n, &out), "ambiguous bit space rejected");

    // --- detector -------------------------------------------------------------
    hb_ir_detector_t det;
    memset(&det, 0, sizeof det);
    CHECK(det.frames == 0 && det.rejected == 0, "detector resets to zero");
    n = hb_ir_encode_nec(&t, buf, sizeof(buf) / sizeof(buf[0]));
    CHECK(hb_ir_detector_feed(&det, buf, n), "detector accepts good frame");
    CHECK(det.frames == 1 && det.rejected == 0, "detector counts frame");
    CHECK(det.last.addr == 0x1234 && det.last.cmd == 0x56 && det.last.repeats == 1,
          "detector remembers last");
    CHECK(!hb_ir_detector_feed(&det, corrupt, n), "detector rejects bad frame");
    CHECK(det.frames == 1 && det.rejected == 1, "detector counts rejection");
    CHECK(det.last.addr == 0x1234, "rejection does not overwrite last");
    memset(&det, 0, sizeof det);
    CHECK(det.frames == 0 && det.rejected == 0 && det.last.addr == 0,
          "detector reset clears state");
    CHECK(!hb_ir_detector_feed(NULL, buf, n), "NULL detector rejected");
    /* A held button: more repeat codes than the TX cap still decode,
     * saturating the count, and a trailing idle space is not a refusal. */
    {
        uint32_t held[67 + 4 * 6 + 1];
        hb_ir_target_t one = { .addr = 0x1234, .cmd = 0x56, .repeats = 1 };
        size_t hn = hb_ir_encode_nec(&one, held, 67);
        for (int r = 0; r < 6; r++) {
            held[hn++] = r == 0 ? 43000 : 98190;
            held[hn++] = 9000; held[hn++] = 2250; held[hn++] = 560;
        }
        held[hn++] = 200000;   /* idle */
        hb_ir_target_t hout;
        CHECK(hb_ir_decode_nec(held, hn, &hout) && hout.repeats == HB_IR_MAX_REPEATS,
              "held button decodes with saturated repeats and trailing idle");
    }

    // --- describe ---------------------------------------------------------------
    char text[64];
    hb_ir_target_describe(&t, text, sizeof(text));
    CHECK(strcmp(text, "nec addr=0x1234 cmd=0x56 repeats=1") == 0,
          "describe format exact");
    hb_ir_target_t zero = { .addr = 0, .cmd = 0, .repeats = 3 };
    hb_ir_target_describe(&zero, text, sizeof(text));
    CHECK(strcmp(text, "nec addr=0x0000 cmd=0x00 repeats=3") == 0,
          "describe zero-pads");
    hb_ir_target_describe(NULL, text, sizeof(text));
    CHECK(strcmp(text, "nec invalid") == 0, "describe NULL is invalid, not empty");
    char tiny[8];
    hb_ir_target_describe(&t, tiny, sizeof(tiny));
    CHECK(tiny[sizeof(tiny) - 1] == '\0', "describe always NUL-terminates");

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
