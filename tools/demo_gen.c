#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
char *fmt_u(char *d, uint16_t v){ return d + sprintf(d,"%u",v); }
char *fmt_tenths(char *d, uint16_t v){ return d + sprintf(d,"%u.%u",v/10,v%10); }
static uint16_t checksum(const uint8_t *p, uint16_t n){ uint16_t s=0x1234; while(n--){ s=(uint16_t)((s<<1)|(s>>15)); s^=*p++; s+=0x0101; } return s; }
#include "/tmp/orion-gb/ai.c"
static int en;
static void step(void){ game_end_turn(); if(g.enc_kind!=ENC_NONE){ enc_resolve(0); g.enc_kind=ENC_NONE; } g.council=0; }
int main(int argc,char**argv){
  int t,i; uint8_t sav[8192]; uint16_t c;
  int seed=atoi(argv[2]), pre=atoi(argv[3]), flight=atoi(argv[4]), nf=atoi(argv[5]), nd=atoi(argv[6]), nc=atoi(argv[7]);
  ng.seed=seed; ng.map=0; ng.opps=1; ng.size=0; ng.race=RACE_TERRAN; game_new(RACE_TERRAN);
  for(i=0;i<NUM_RACES;i++) if(i!=g.player && (g.inplay>>i&1)) en=i;
  int ph=map_home(0), eh=map_home(1);
  g.met|=(1<<en); g.races[en].rel=REL_NEUTRAL;
  for(t=0;t<pre;t++){ g.races[en].attitude=40; step(); }
  for(i=0;i<EXPLORED_BYTES;i++) g.races[g.player].explored[i]=0xFF;
  for(i=0;i<nf;i++) add_ship(g.player,ph,SH_FIGHTER);
  for(i=0;i<nd;i++) add_ship(g.player,ph,SH_DESTROYER);
  for(i=0;i<nc;i++) add_ship(g.player,ph,SH_CRUISER);
  g.races[g.player].credits=150;
  { int fi=-1; uint8_t cnt[NUM_SHIPS]; for(i=0;i<MAX_FLEETS;i++) if(g.fleets[i].owner==g.player&&g.fleets[i].loc==ph&&fleet_total(&g.fleets[i])){fi=i;break;}
    memcpy(cnt,g.fleets[fi].n,NUM_SHIPS); cnt[SH_SCOUT]=0; cnt[SH_COLONIZER]=0; cnt[SH_TRANSPORT]=0;
    fprintf(stderr,"send eta %d\n",fleet_eta(fi,eh,cnt)); fleet_send(fi,eh,cnt); }
  for(t=0;t<flight;t++){ g.races[en].attitude=40; step(); }
  g.met&=~(1<<en); g.races[en].attitude=20; g.races[en].rel=REL_NEUTRAL;
  g.enc_kind=ENC_NONE; g.council=0; g.sel=ph;
  fprintf(stderr,"turn %d enemy race %d home %d player home %d\n",g.turn,en,eh,ph);
  memset(sav,0,sizeof sav);
  memcpy(sav,"OG12",4); c=checksum((uint8_t*)&g,sizeof g); sav[4]=c&255; sav[5]=c>>8; memcpy(sav+6,&g,sizeof g);
  memcpy(sav+0x1F00,"OPT1",4); { Options o={1,0,1,0}; c=checksum((uint8_t*)&o,sizeof o); sav[0x1F04]=c&255; sav[0x1F05]=c>>8; memcpy(sav+0x1F06,&o,sizeof o); }
  { FILE*f=fopen(argv[1],"wb"); fwrite(sav,1,sizeof sav,f); fclose(f); }
  { FILE*f=fopen("demo_game.bin","wb"); fwrite(&g,1,sizeof g,f); fclose(f); }
  return 0; }
