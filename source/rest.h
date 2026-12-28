#pragma once
#include <stdint.h>

/* English EX3 v9, verified by run_game before execution. Follow the P1
   slot every frame. Only touch the two current values in the live record.
   These are guest addresses, never host pointers or save offsets. */
typedef struct {
    uint32_t player,stats,hp_clock,sp_clock;
    uint64_t last_us,active_us;
    int finished;
} RestTimer;
enum { P1_SLOT=0xadff5c, PLAYER_ACTION=0x60, PLAYER_STATS=0x814,
       PLAYER_STANCE=0x834, STAT_OWNER=8, CUR_HP=24, MAX_HP=28,
       CUR_SP=32, MAX_SP=36, HP_CLOCK=48, SP_CLOCK=52, REST_FLAG=56 };
static inline int rest_address(uint32_t a,unsigned size){
    return a>=0x00400000u && !(a&3u) && a<=MEM_SIZE-size;
}
static inline int rest_frame(RestTimer *t,int gameplay,uint64_t now){
    uint32_t p=gameplay?rd32(P1_SLOT):0;
    if(!rest_address(p,PLAYER_STANCE+4))goto cancel;
    /* Low byte only. The upper bytes change as the action animates.
       12 enters a crouch, 13 holds it. A low guard also has stance 2. */
    unsigned action=rd8(p+PLAYER_ACTION);
    if((action!=12 && action!=13) || rd32(p+PLAYER_STANCE)!=2)goto cancel;
    uint32_t s=rd32(p+PLAYER_STATS);
    if(!rest_address(s,REST_FLAG+4) || rd32(s+STAT_OWNER)!=p)goto cancel;
    uint32_t hp=rd32(s+CUR_HP),sp=rd32(s+CUR_SP);
    uint32_t mh=rd32(s+MAX_HP),ms=rd32(s+MAX_SP);
    if(!hp || hp>mh || sp>ms || mh>INT32_MAX || ms>INT32_MAX)goto cancel;
    uint32_t hc=rd32(s+HP_CLOCK),sc=rd32(s+SP_CLOCK);
    if(t->player!=p || t->stats!=s || now<t->last_us){
        *t=(RestTimer){.player=p,.stats=s};
    }else if(t->active_us<1000000 && (hc!=t->hp_clock || sc!=t->sp_clock)){
        /* Pausing freezes both recovery counters. Count real time on
           active frames, ignoring long stalls and suspend/resume gaps. */
        uint64_t dt=now-t->last_us;
        if(dt<=100000)t->active_us+=dt;
    }
    t->last_us=now;t->hp_clock=hc;t->sp_clock=sc;
    if(!t->finished && t->active_us>=1000000 && action==13 && rd32(s+REST_FLAG)==1){
        t->finished=1;
        if(hp<mh)wr32(s+CUR_HP,mh);
        if(sp<ms)wr32(s+CUR_SP,ms);
        return hp<mh || sp<ms;
    }
    return 0;
cancel:
    *t=(RestTimer){0};
    return 0;
}
