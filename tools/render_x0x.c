/* Renders the TR-909 / TR-707 / TR-808 voice models of ReplicantX0X (MIT) to WAV files. */
#include "rx_drums.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(int c,char**v){
  static rx_drum_kit k; static float b[44100*3];
  const char*kn[3]={"909","707","808"};
  const char*vn[11]={"BD","SD","LT","MT","HT","RS","CP","CH","OH","CC","RC"};
  for(int kit=0;kit<3;kit++)for(int i=0;i<11;i++){
    uint8_t p[RX_DRUM_VOICES][RX_DP_COUNT];
    for(int a=0;a<11;a++){for(int q=0;q<RX_DP_COUNT;q++)p[a][q]=64;p[a][RX_DP_LEVEL]=100;}
    p[RX_BD][RX_DP_DECAY]=80;
    rx_drums_init(&k,44100);rx_drums_set_kit(&k,kit);rx_drums_apply_params(&k,p);
    rx_drums_trigger(&k,i,1,0);
    for(int n=0;n<44100*3;n++)b[n]=k.v[i].active?rx_drum_voice_tick(&k.v[i]):0;
    char f[300];snprintf(f,300,"%s/%s_%s.f32",v[1],kn[kit],vn[i]);
    FILE*o=fopen(f,"wb");fwrite(b,4,44100*3,o);fclose(o);
  } return 0;}
