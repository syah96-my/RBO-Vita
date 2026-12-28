#include <stdio.h>
#include <string.h>
#include <assert.h>
enum {
#include "masks.h"
};
void dx_set_key(int,int);
static unsigned char keystate[256];
#include "padmap.h"
static unsigned map[9];
static unsigned expected[]={0x23,0x31,0x30,0x32,0x2c,0x2d,0x2e,0x2f,0x10,1};
static unsigned physical[]={16,64,128,32,16384,8192,32768,4096,8,1};
static void press(unsigned b,int x,int y,unsigned want){
    pad_keys(pad_directions(b,x,y),map);
    for(int i=0;i<10;i++)assert(keystate[expected[i]]==((want&physical[i])?128:0));
}
int main(int argc,char**argv){
    FILE* fp=fopen(argv[1],"rb");assert(fp && !fseek(fp,76,0) && fread(map,4,9,fp)==9);fclose(fp);
    assert(!memcmp(map,expected,sizeof map));
    for(int n=0;n<1024;n++){
        unsigned b=0;for(int i=0;i<10;i++)if(n&(1<<i))b|=physical[i];
        press(b,128,128,b);
        if(b&240)press(b,0,255,b);
    }
    puts("P1 KeyConfig.v4 offset 76 matched H N B M Z X C V Q. Select maps to Escape.");
    puts("All 1024 combinations passed, with drift checks on every D-pad combination.");
    for(int a=8192;a<=16384;a*=2)for(int r=32;r<=128;r*=4){
        press(64,128,128,64);press(64|r,128,128,64|r);press(r|a,128,128,r|a);press(0,128,128,0);
        int x=r==32?255:0;
        press(0,128,255,64);press(0,x,255,64|r);press(a,x,128,r|a);press(0,128,128,0);
        press(4096,128,128,4096);press(0,128,128,0);press(64,128,128,64);press(0,128,128,0);press(64|a,128,128,64|a);press(0,128,128,0);
    }
    puts("Quarter circles in both directions, Cross/Circle, both movement inputs, Triangle and double-down releases passed.");
    MoveGuide g={0};guide_input(&g,0,0);guide_input(&g,128,1);assert(!g.open);
    guide_input(&g,128,128);guide_input(&g,128,0);assert(g.open && !g.index);
    for(int i=1;i<=6;i++){guide_input(&g,128,128);for(int j=0;j<8;j++)guide_input(&g,255,128);assert(g.open && g.index==i%6);}
    guide_input(&g,128,128);guide_input(&g,0,128);assert(g.index==5);
    guide_input(&g,128,128);guide_input(&g,128,255);assert(!g.open);
    puts("Right stick neutral, open, cycling both ways, hold and close passed.");
}
