/* Build from source/ with cc -O2 -ffp-contract=off checks/check-strip.c */
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define MEM_SIZE 256
static uint8_t gmem[MEM_SIZE];
static float edge(float ax,float ay,float bx,float by,float px,float py){
    return (bx-ax)*(py-ay)-(by-ay)*(px-ax);
}
#include "../strip.h"
static int tri(StripPoint a, StripPoint b, StripPoint c){
    float area=edge(a.x,a.y,b.x,b.y,c.x,c.y);
    if((a.x<=0 && b.x<=0 && c.x<=0) || (a.x>=640 && b.x>=640 && c.x>=640) ||
       (a.y<=0 && b.y<=0 && c.y<=0) || (a.y>=480 && b.y>=480 && c.y>=480))return 0;
    return (area>0)-(area<0);
}
static unsigned seed=31337;
static unsigned rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
int main(void){
    const uint16_t ids[]={0,1,2,3};
    memcpy(gmem+3,ids,8);
    StripPoint p[4],res[4];
    unsigned hits=0;
    for(int t=0;t<100000;t++){
        for(int i=0;i<4;i++){
            p[i].x=t%2 ? (int)(rnd()%1281)-320 : ((int)(rnd()%5)-1)*320;
            p[i].y=t%2 ? (int)(rnd()%961)-240 : ((int)(rnd()%5)-1)*240;
            memcpy(gmem+128+i*32,&p[i],sizeof *p);
        }
        int a=tri(p[0],p[1],p[2]),b=tri(p[2],p[1],p[3]);
        int winding=strip_quad(res,128,3);
        assert(winding==(a==b?a:0));
        if(winding){assert(!memcmp(p,res,sizeof p));hits++;}
    }
    assert(!strip_quad(res,129,3) && !strip_quad(res,128,249) && !strip_quad(res,128,0));
    uint16_t other[]={1,0,3,2};
    memcpy(gmem+3,other,8);
    assert(!strip_quad(res,128,3));
    printf("PASS - 100000 strips, %u accepted\n",hits);
}

