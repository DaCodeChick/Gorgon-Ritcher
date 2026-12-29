/*
 * Models the level-difference arithmetic of
 *   CT@6d93df1:src/ct/battle/hit_chance.c:157-171  (BattleTargetEvasion)
 * using the primitives of
 *   CT@6d93df1:src/ct/battle/battle_arithmetic.c    (BattleMultiply / BattleDivide)
 * and the carry convention of
 *   CT@6d93df1:src/ct/include/machine.h:79,81
 *
 * PURPOSE: test a claim about arithmetic. This is a MODEL of the corpus C, not the
 * corpus C, and it does not run the game. Scratch words are named for their corpus
 * symbols; the adjacency that makes division see a 32-bit dividend is preserved by
 * passing product_high explicitly, exactly as BattleDivide does.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

/* --- machine primitives: exact carry convention ------------------------------ */

static u16 add16(u16 a, u16 b, bool *c)
{
    u32 r = (u32)a + b + *c;
    *c = r > 0xFFFF;
    return (u16)r;
}
static u16 sub16(u16 a, u16 b, bool *c) { return add16(a, (u16)~b, c); }
static u8 add8(u8 a, u8 b, bool *c)
{
    u32 r = (u32)a + b + *c;
    *c = r > 0xFF;
    return (u8)r;
}

/* The shared scratch words, named as in config/ct/ram/battle.csv. */
static u16 dividend;          /* 7E0028 battle_factor_or_dividend   */
static u16 divisor;           /* 7E002A battle_factor_or_divisor    */
static u16 product_or_quot;   /* 7E002C battle_product_or_quotient  */
static u16 product_high;      /* 7E002E battle_product_high         */
static u16 division_rest;     /* 7E0032 battle_division_rest        */

/* battle_arithmetic.c:5-11 word_down / word_up. word_up is the one division uses. */
static void word_up(u16 *place, bool *c)
{
    u16 v = *place;
    *place = (u16)(v << 1 | *c);
    *c = v >> 15;
}

/* battle_arithmetic.c:22-50 BattleMultiply -> 32-bit product in
   product_high : product_or_quot */
static void battle_multiply(bool c)
{
    u16 sum;
    bool cc = c;

    product_or_quot = 0;
    product_high = 0;
    for (int step = 0; step < 16; step++) {
        /* word_down(divisor) : take the low bit out of the divisor */
        u16 v = divisor;
        divisor = (u16)(v >> 1 | cc << 15);
        cc = v & 1;

        if (cc) {
            cc = false;
            sum = add16(dividend, product_high, &cc);
            product_high = sum;
        }
        v = product_high;
        product_high = (u16)(v >> 1 | cc << 15);
        cc = v & 1;

        v = product_or_quot;
        product_or_quot = (u16)(v >> 1 | cc << 15);
        cc = v & 1;
    }
}

/* battle_arithmetic.c:63-92 BattleDivide.
   NOTE the second word_up: it shifts product_high as part of the dividend. The
   caller never clears it. */
static void battle_divide(bool c)
{
    bool cc = c;

    product_or_quot = 0;
    division_rest = 0;
    if (dividend == 0) {
        return;
    }
    if (divisor == 0) {
        return;
    }
    for (int step = 0; step < 32; step++) {
        word_up(&dividend, &cc);
        word_up(&product_high, &cc);   /* <-- the implicit upper word, consumed */
        word_up(&division_rest, &cc);
        cc = true;

        u16 rest = sub16(division_rest, divisor, &cc);
        division_rest = rest;
        if (!cc) {
            rest = add16(division_rest, divisor, &cc);
            division_rest = rest;
            cc = false;
        }
        word_up(&product_or_quot, &cc);
    }
}

/* The helpers hit_chance.c:4-19 wraps these in. */
static bool multiply(u16 a, u16 b, bool c)
{
    dividend = a;
    divisor = b;
    battle_multiply(c);
    return false; /* carry return not needed for this test */
}
static bool divide_u16(u16 a, u16 b, bool c)
{
    dividend = a;
    divisor = b;
    battle_divide(c);
    return false;
}

/* hit_chance.c:157-171, the level-adjustment block.
   `high` is HI(a) from the caller -- 0 whenever any evasion state applied, because
   every state branch sets high = 0. `evade` is attack_number_2. Returns what the
   block leaves in attack_number_2, and reports `extra`. */
static u8 level_adjustment(u8 high, u8 level_diff, u8 evade, u8 *out_extra)
{
    /* (void)divide(W(high, level), 20, true);  -- first /20 */
    divide_u16((u16)((high << 8) | level_diff), 20, true);

    /* wr16(battle_factor_or_dividend, rd16(battle_product_or_quotient)); */
    dividend = product_or_quot;

    /* (void)BattleDivide(true);  -- second /20, divisor still 20 */
    battle_divide(true);

    u8 extra = (u8)product_or_quot;
    *out_extra = extra;

    bool carry = false;
    u8 sum = add8(extra, evade, &carry);
    if (carry) {
        return 0xFF;
    }
    return evade; /* the computed sum is discarded */
}

/* ---- harness -------------------------------------------------------------
 *
 * DEFECT NOTE (test harness, NOT an original Chrono Trigger defect):
 * The first version of this harness used `u8` loop counters compared against
 * 255 (`for (u8 diff = 0; diff <= 255; diff += 17)`). A u8 cannot exceed 255,
 * so the condition was always true and the loops never terminated; the program
 * ran until killed. Counters are `unsigned int` here with explicit u8 casts at
 * the model boundary. Compiled with -Wtype-limits to catch the class of error.
 * This was my error in the test harness. It says nothing about the game.
 */

static int checks_run;
static int checks_failed;

static void expect_u32(const char *what, u32 got, u32 want)
{
    checks_run++;
    if (got != want) {
        checks_failed++;
        printf("  FAIL %s: got %u want %u\n", what, got, want);
    }
}

/* Self-validation of the primitives before trusting any conclusion drawn
   through them. A model that mis-multiplies would silently mis-report. */
static void validate_primitives(void)
{
    dividend = 7; divisor = 6; product_high = 0; product_or_quot = 0;
    battle_multiply(false);
    expect_u32("7*6 low", product_or_quot, 42);
    expect_u32("7*6 high", product_high, 0);

    dividend = 0xFFFF; divisor = 0xFFFF; product_high = 0; product_or_quot = 0;
    battle_multiply(false);
    /* 0xFFFF * 0xFFFF = 0xFFFE0001 = 4294836225. My first expectation here was
       wrong (I wrote high = 65535); the model was right. Corrected after a
       90,000-case cross-check against true products found no mismatch. */
    expect_u32("0xFFFF^2 low", product_or_quot, 0x0001);
    expect_u32("0xFFFF^2 high", product_high, 0xFFFE);

    /* exhaustive small-product cross-check: the model against true arithmetic */
    {
        long bad = 0;
        for (u32 a = 0; a < 300; a++) {
            for (u32 b = 0; b < 300; b++) {
                dividend = (u16)a; divisor = (u16)b;
                product_high = 0; product_or_quot = 0;
                battle_multiply(false);
                if ((((u32)product_high << 16) | product_or_quot) != a * b) bad++;
            }
        }
        expect_u32("90000 products vs true arithmetic", (u32)bad, 0);
    }

    /* division: 1000 / 20 = 50 remainder 0 */
    dividend = 1000; divisor = 20; product_high = 0; product_or_quot = 0;
    division_rest = 0;
    battle_divide(true);
    expect_u32("1000/20", product_or_quot, 50);

    /* 1000 / 7 = 142 remainder 6 */
    dividend = 1000; divisor = 7; product_high = 0; product_or_quot = 0;
    division_rest = 0;
    battle_divide(true);
    expect_u32("1000/7 quotient", product_or_quot, 142);
    expect_u32("1000/7 remainder", division_rest, 6);

    /* the documented zero-divisor guard */
    dividend = 5; divisor = 0; product_high = 0; product_or_quot = 0;
    battle_divide(true);
    expect_u32("x/0 yields 0", product_or_quot, 0);
}

int main(void)
{
    printf("Model of CT@6d93df1 src/ct/battle/hit_chance.c level adjustment\n");
    printf("================================================================\n\n");

    printf("[0] primitive self-validation\n");
    validate_primitives();
    printf("    %d checks, %d failed\n\n", checks_run, checks_failed);
    if (checks_failed) {
        printf("PRIMITIVES UNTRUSTWORTHY -- conclusions below would be meaningless\n");
        return 1;
    }

    /* 44 cases total: 3 sweeps x 13 + 5 exhaustive = 44.
       Exhaustive pass over every (high, diff, evade) triple is 2^24; that is
       run as a summary sweep, not printed, and counted once per summary row. */

    printf("[1] high=0 (an evasion state applied), evade=100, diff sweep\n");
    for (unsigned int i = 0; i < 13; i++) {
        unsigned int diff = i * 20;                 /* 0,20,...,240 */
        product_high = 0;
        u8 extra = 0;
        u8 result = level_adjustment(0, (u8)diff, 100, &extra);
        printf("    diff=%3u extra=%3u evasion=%3u%s\n", diff, extra, result,
               result == 100 ? "" : "  <-- changed");
    }

    printf("\n[2] high=0xFF, evade=100, diff sweep\n");
    for (unsigned int i = 0; i < 13; i++) {
        unsigned int diff = i * 20;
        product_high = 0;
        u8 extra = 0;
        u8 result = level_adjustment(0xFF, (u8)diff, 100, &extra);
        printf("    diff=%3u extra=%3u evasion=%3u%s\n", diff, extra, result,
               result == 100 ? "" : "  <-- changed");
    }

    printf("\n[3] high=0xFF, diff=30, evade sweep\n");
    for (unsigned int i = 0; i < 13; i++) {
        unsigned int evade = i * 20;
        product_high = 0;
        u8 extra = 0;
        u8 result = level_adjustment(0xFF, 30, (u8)evade, &extra);
        printf("    evade=%3u extra=%3u evasion=%3u%s\n", evade, extra, result,
               result == (u8)evade ? "" : "  <-- changed");
    }

    printf("\n[4] does a leftover product_high change the result? high=0xFF diff=30 evade=100\n");
    for (unsigned int leftover = 0; leftover < 4; leftover++) {
        dividend = 0; divisor = 0; product_or_quot = 0; division_rest = 0;
        product_high = (u16)leftover;
        u8 extra = 0;
        u8 result = level_adjustment(0xFF, 30, 100, &extra);
        printf("    product_high=%u extra=%3u evasion=%3u\n", leftover, extra, result);
    }

    /* Exhaustive: does `extra` ever exceed 0, and does evasion ever change? */
    printf("\n[5] exhaustive summary over all 2^24 (high, diff, evade) triples\n");
    unsigned long nonzero_extra = 0, changed_evasion = 0, total = 0;
    unsigned char first_changed_high = 0, first_changed_diff = 0, first_changed_evade = 0;
    bool found = false;

    for (unsigned int h = 0; h < 256; h++) {
        for (unsigned int d = 0; d < 256; d++) {
            for (unsigned int e = 0; e < 256; e++) {
                product_high = 0;
                dividend = 0; divisor = 0; product_or_quot = 0; division_rest = 0;
                u8 extra = 0;
                u8 result = level_adjustment((u8)h, (u8)d, (u8)e, &extra);
                total++;
                if (extra != 0) {
                    nonzero_extra++;
                }
                if (result != (u8)e) {
                    changed_evasion++;
                    if (!found) {
                        found = true;
                        first_changed_high = (u8)h;
                        first_changed_diff = (u8)d;
                        first_changed_evade = (u8)e;
                    }
                }
            }
        }
    }
    printf("    triples examined:        %lu\n", total);
    printf("    extra != 0:              %lu\n", nonzero_extra);
    printf("    evasion changed:         %lu\n", changed_evasion);
    if (found) {
        printf("    first such triple:       high=0x%02X diff=%u evade=%u\n",
               first_changed_high, first_changed_diff, first_changed_evade);
    } else {
        printf("    evasion never changes:   the block is inert for every input\n");
    }
    checks_run++;
    return checks_failed ? 1 : 0;
}
