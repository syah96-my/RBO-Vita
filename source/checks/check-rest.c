/* Plain C test. Use a simulated 16 MiB guest with no game or save access. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define MEM_SIZE (16u<<20)
static uint8_t ram[MEM_SIZE];
static unsigned writes;
static uint8_t rd8(unsigned a){assert(a<MEM_SIZE);return ram[a];}
static uint32_t rd32(unsigned a){
    uint32_t v;assert(a<=MEM_SIZE-4);memcpy(&v,ram+a,4);return v;
}
static void put(unsigned a,uint32_t value){
    assert(a<=MEM_SIZE-4);memcpy(ram+a,&value,4);
}
static void wr32(unsigned a,uint32_t value);
#include "rest.h"
enum { P=0xbd3fc0, S=0xcc0000 };
static void wr32(unsigned a,uint32_t value){
    assert(a==S+CUR_HP || a==S+CUR_SP);
    ++writes;put(a,value);
}
static RestTimer t;
static void init(void){
    t=(RestTimer){0};
    writes=0;
    put(P1_SLOT,P);put(P+PLAYER_STATS,S);put(P+PLAYER_STANCE,2);
    put(P+PLAYER_ACTION,12);put(S+STAT_OWNER,P);put(S+REST_FLAG,1);
    put(S+CUR_HP,590);put(S+MAX_HP,1771);put(S+CUR_SP,48);put(S+MAX_SP,145);
    put(S+HP_CLOCK,0);put(S+SP_CLOCK,0);
}
static int step(uint64_t now){
    put(S+HP_CLOCK,rd32(S+HP_CLOCK)+1);
    return rest_frame(&t,1,now);
}
static void hold(unsigned fps){
    init();assert(!step(0));
    for(unsigned i=1;i<=fps;i++){
        put(P+PLAYER_ACTION,(i<<8)|13);
        int filled=step(1000000ull*i/fps);
        assert(filled==(i==fps));
        if(!filled)assert(!writes && rd32(S+CUR_HP)==590 && rd32(S+CUR_SP)==48);
    }
    assert(writes==2 && rd32(S+CUR_HP)==1771 && rd32(S+CUR_SP)==145);
    put(S+CUR_SP,0);
    assert(!step(1050000) && writes==2 && rd32(S+CUR_SP)==0);
}
static void wait_ten(void){
    for(int j=1;j<=10;j++)assert(!step(50000ull*j));
}
int main(void){
    hold(60);hold(50);hold(40);hold(30);hold(25);hold(20);hold(15);hold(10);
    init();put(P+PLAYER_ACTION,13);wait_ten();
    for(unsigned i=11;i<60;i++)assert(!rest_frame(&t,1,i*50000));
    assert(t.active_us==450000);
    assert(!step(9000000) && t.active_us==450000);
    for(unsigned i=1;i<=11;i++)assert(step(9000000+i*50000)==(i==11));
    unsigned actions[]={0,4,14,45};
    for(unsigned j=0;j<sizeof actions/sizeof *actions;j++){
        init();put(P+PLAYER_ACTION,13);wait_ten();
        put(P+PLAYER_ACTION,actions[j]);
        assert(!step(550000) && !t.active_us && !writes);
    }
    init();wait_ten();assert(!rest_frame(&t,0,550000) && !t.player);
    init();wait_ten();put(S+CUR_HP,0);assert(!step(550000) && !t.player);
    init();wait_ten();put(S+STAT_OWNER,P+4);assert(!step(550000) && !t.player);
    init();wait_ten();put(P+PLAYER_STATS,MEM_SIZE-8);assert(!step(550000) && !t.player);
    init();wait_ten();put(P1_SLOT,UINT32_MAX);assert(!step(550000) && !t.player);
    init();put(S+CUR_SP,0);put(S+CUR_HP,1771);put(P+PLAYER_ACTION,13);
    for(unsigned i=0;i<=20;i++)assert(step(i*50000)==(i==20));
    assert(writes==1 && rd32(S+CUR_SP)==145);
    puts("Rest passed at 10, 15, 20, 25, 30, 40, 50 and 60 FPS.");
    puts("Pause, stalls, interruption, death, record validation, full HP, zero SP and single refill passed.");
}
