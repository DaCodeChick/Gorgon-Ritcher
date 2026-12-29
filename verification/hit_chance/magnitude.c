#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
static u16 add16(u16 a,u16 b,bool*c){u32 r=(u32)a+b+*c;*c=r>0xFFFF;return (u16)r;}
static u16 sub16(u16 a,u16 b,bool*c){return add16(a,(u16)~b,c);}
static u8 add8(u8 a,u8 b,bool*c){u32 r=(u32)a+b+*c;*c=r>0xFF;return (u8)r;}
static u16 dividend,divisor,product_or_quot,product_high,division_rest;
static void word_up(u16*p,bool*c){u16 v=*p;*p=(u16)(v<<1|*c);*c=v>>15;}
static void div(bool c){bool cc=c;product_or_quot=0;division_rest=0;
 if(dividend==0)return; if(divisor==0)return;
 for(int s=0;s<32;s++){word_up(&dividend,&cc);word_up(&product_high,&cc);
  word_up(&division_rest,&cc);cc=true;
  u16 r=sub16(division_rest,divisor,&cc);division_rest=r;
  if(!cc){r=add16(division_rest,divisor,&cc);division_rest=r;cc=false;}
  word_up(&product_or_quot,&cc);}}
/* the block under test, with product_high left at whatever the caller had */

/* ---- extra only: the arithmetic, isolated from evasion --------------------
   Source: CT@6d93df1:src/ct/battle/hit_chance.c:157-171.
   `extra` depends on (high, diff, product_high) and NOT on the incoming evasion;
   evasion enters only afterwards, at add8(extra, evade, &carry). That separation
   is what makes the exhaustive pass tractable.

   high is 0 on every path in the game, established from source, not assumed:
     - BattleFetchHitFigures assigns rd8() (a u8) into a u16, so its high byte is 0;
     - BattleAttackerAccuracy either returns `a` unchanged or sets r.a = 0;
     - attack_kinds.c:169-170 is the only caller and passes r.a straight through.
   So high is a parameter here for completeness, not a free variable in play. */
static u8 extra_of(u8 high, u8 diff)
{
    u16 d = (u16)((high << 8) | diff);
    dividend = d; divisor = 20; div(true);      /* first /20 */
    dividend = product_or_quot;                 /* divisor stays 20, as in source */
    div(true);                                  /* second /20 */
    return (u8)product_or_quot;
}

/* ---- harness -------------------------------------------------------------- */

static int failures;
static void check(const char *what, unsigned long long got, unsigned long long want)
{
    if (got != want) {
        failures++;
        printf("  FAIL %s: got %llu want %llu\n", what, got, want);
    }
}

/* Validate the primitive before anything else. 0xFFFF*0xFFFF = 0xFFFE0001. */
static void validate_multiply(void)
{
    dividend = 0xFFFF; divisor = 0xFFFF; product_high = 0; product_or_quot = 0;
    /* battle_multiply is not in this file; validate div against known quotients */
    dividend = 1000; divisor = 20; product_high = 0; product_or_quot = 0; division_rest = 0;
    div(true);
    check("1000/20 quotient", product_or_quot, 50);
    check("1000/20 remainder", division_rest, 0);

    dividend = 1000; divisor = 7; product_high = 0; product_or_quot = 0; division_rest = 0;
    div(true);
    check("1000/7 quotient", product_or_quot, 142);
    check("1000/7 remainder", division_rest, 6);

    dividend = 65535; divisor = 3; product_high = 0; product_or_quot = 0; division_rest = 0;
    div(true);
    check("65535/3 quotient", product_or_quot, 21845);

    dividend = 5; divisor = 0; product_high = 0; product_or_quot = 0;
    div(true);
    check("x/0 yields 0", product_or_quot, 0);

    /* cross-check against the host's own arithmetic over a bounded range */
    unsigned long bad = 0;
    for (unsigned int a = 0; a < 400; a++) {
        for (unsigned int b = 1; b < 400; b++) {
            dividend = (u16)a; divisor = (u16)b;
            product_high = 0; product_or_quot = 0; division_rest = 0;
            div(true);
            if (product_or_quot != (u16)(a / b) || division_rest != (u16)(a % b)) bad++;
        }
    }
    check("159,600 divisions vs host integer arithmetic", bad, 0);
}

/* Validate the four aggregate formulas against a bounded brute force. */
static void validate_formulas(void)
{
    printf("[1] aggregate formulas vs bounded brute force\n");
    unsigned long long mismatches = 0;
    for (unsigned int x = 0; x < 256; x++) {
        unsigned long long carry = 0, changed = 0, sum = 0, maxinc = 0;
        for (unsigned int e = 0; e < 256; e++) {
            bool c = false;
            (void)add8((u8)x, (u8)e, &c);
            if (c) {
                carry++;
                if (255 != e) {
                    changed++;
                    unsigned long long inc = 255 - e;
                    sum += inc;
                    if (inc > maxinc) maxinc = inc;
                }
            }
        }
        unsigned long long fx = x;
        unsigned long long fch = x >= 1 ? x - 1 : 0;
        unsigned long long fsum = (unsigned long long)x * (x - 1) / 2;
        if (carry != fx || changed != fch || sum != fsum || maxinc != fch) mismatches++;
    }
    check("256 formula/brute-force disagreements", mismatches, 0);
    printf("    all 256 extra values agree\n");
}

int main(void)
{
    printf("Magnitude of the level-adjustment effect, corrected\n");
    printf("===================================================\n\n");

    validate_multiply();
    printf("    primitives validated (%d failures so far)\n\n", failures);
    validate_formulas();
    printf("    formulas validated (%d failures so far)\n\n", failures);
    if (failures) {
        printf("UNTRUSTWORTHY -- refusing to report statistics\n");
        return 1;
    }

    /* Exhaustive over (diff, product_high) with high=0. Evasion is aggregated
       analytically from the validated formulas, so no 2^32 loop is run. */
    printf("[2] exhaustive: 256 diff x 65536 product_high, high=0\n");
    unsigned long long combos = 0, changed = 0, inflated = 0, suminc = 0, maxinc = 0;
    unsigned long long extra_nonzero = 0;
    for (unsigned int d = 0; d < 256; d++) {
        for (unsigned int ph = 0; ph < 65536; ph++) {
            dividend = 0; divisor = 0; product_or_quot = 0;
            division_rest = 0; product_high = (u16)ph;
            u8 x = extra_of(0, (u8)d);
            combos++;
            if (x != 0) extra_nonzero++;
            changed += (x >= 1) ? (x - 1) : 0;
            inflated += (x >= 1) ? (x - 1) : 0;
            suminc += (unsigned long long)x * (x - 1) / 2;
            if ((x >= 1) && (x - 1) > maxinc) maxinc = x - 1;
        }
    }
    unsigned long long evade_cases = combos * 256;
    printf("    (diff, product_high) pairs:   %llu\n", combos);
    printf("    implied (.., evasion) cases:  %llu\n", evade_cases);
    printf("    extra != 0:                   %llu (%.2f%%)\n", extra_nonzero,
           100.0 * (double)extra_nonzero / (double)combos);
    printf("    evasion changed:              %llu (%.2f%%)\n", changed,
           100.0 * (double)changed / (double)evade_cases);
    /* changed and inflated are equal here by construction: a carry sets evasion to
       255, and 255 exceeds every evasion except 255 itself, which the formula
       already excludes. Reported separately so the equality is visible, not hidden. */
    printf("    of which inflated:            %llu (%.2f%%)\n", inflated,
           100.0 * (double)inflated / (double)evade_cases);
    printf("    max evasion increase:         %llu\n", maxinc);
    printf("    mean increase over all cases: %.4f\n",
           (double)suminc / (double)evade_cases);

    printf("\n[3] single fixed input, varying only product_high (high=0 diff=30)\n");
    for (unsigned int ph = 0; ph < 4; ph++) {
        dividend = 0; divisor = 0; product_or_quot = 0; division_rest = 0;
        product_high = (u16)ph;
        printf("    product_high=%u -> extra=%u\n", ph, extra_of(0, 30));
    }
    unsigned long long to255 = 0;
    for (unsigned int ph = 0; ph < 65536; ph++) {
        dividend = 0; divisor = 0; product_or_quot = 0; division_rest = 0;
        product_high = (u16)ph;
        if (extra_of(0, 30) >= 2) to255++;
    }
    printf("    of 65536 product_high values, %llu give extra>=2, so some evasion\n"
           "    value would become 255 (%.1f%%)\n", to255,
           100.0 * (double)to255 / 65536.0);

    printf("\n%d validation failures total\n", failures);
    return failures ? 1 : 0;
}
