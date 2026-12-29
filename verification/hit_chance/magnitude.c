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
static u8 lvl(u8 high,u8 diff,u8 evade,u8*extra_out){
 /* divisor stays 20 for BOTH divisions, as in the source: divide() sets it
    and the second BattleDivide never touches it. My first version restored a
    stale divisor here and wrongly reported the block as inert. */
 u16 d=(u16)((high<<8)|diff); dividend=d; divisor=20; div(true);
 dividend=product_or_quot; div(true);
 *extra_out=(u8)product_or_quot; bool carry=false;
 u8 s=add8(*extra_out,evade,&carry); return carry?0xFF:evade;}
int main(void){
 /* What does `high` come from in real play? HI(a) is the caller's high byte.
    Sweep only high=0 and high=0xFF, the values the state branches force or the
    caller can plausibly supply. */
 unsigned long tot=0,changed=0,inflated=0,maxdelta=0; double mean=0;
 for(u32 h=0;h<256;h++)for(u32 d=0;d<256;d++)for(u32 e=0;e<256;e++){
   dividend=0;divisor=0;product_or_quot=0;division_rest=0;product_high=0;
   u8 x; u8 r=lvl((u8)h,(u8)d,(u8)e,&x); tot++;
   if(r!=(u8)e){changed++; if(x>(u8)e)inflated++;
     u32 dl = r>(u8)e ? (u32)r-(u8)e : 0; if(dl>maxdelta)maxdelta=dl; mean+=dl;}}
 printf("triples=%lu evasion changed=%lu (%.1f%%)\n",tot,changed,100.0*changed/tot);
 printf("  of which INFLATED (harder to hit)=%lu (%.1f%% of all)\n",inflated,100.0*inflated/tot);
 printf("  max evasion increase=%u  mean increase=%.2f\n",maxdelta,mean/tot);
 /* product_high sensitivity: the real hazard. Fix high=0xFF,diff=30,evade=100. */
 printf("\nproduct_high sensitivity (high=0xFF diff=30 evade=100):\n");
 long c255=0; for(u32 ph=0;ph<65536;ph++){
   dividend=0;divisor=0;product_or_quot=0;division_rest=0;product_high=(u16)ph;
   u8 x; u8 r=lvl(0xFF,30,100,&x); if(r==0xFF)c255++;}
 printf("  of 65536 leftover product_high values, %lu give evasion=255 (%.1f%%)\n",
        c255,100.0*c255/65536);
 return 0;}
