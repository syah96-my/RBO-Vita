#pragma once
#include "skillbar.h"
#include "padmap.h"

/* Indices into each job's commands in skills.def. The three banks use
   L + Cross/Circle/Square/Triangle, R + Up/Right/Down/Left, then
   R + Cross/Circle/Square/Triangle. Never depend on the visible page. */
static const unsigned char shortcut_order[6][12]={
    {0,1,2,3},                    // Bash, Magnum Break, Endure, Provoke
    {0,1,2,3},                    // Double Strafe, Charge Arrow, Shower, Focus
    {0,1,2,3, 4,5,6,7, 8,9,10,11},
    {4,0,1,2, 3,5,6,7},           // Holy Light and Heal first
    {1,2,0,3, 4,5,6,7},           // Envenom and Double Attack first
    {1,0,2,3}                     // Mammonite, Cart, Loud Voice, Counter
};
typedef struct {unsigned previous,consumed;} ShortcutPad;
static inline int shortcut_page(int first,int bank){
    return first+bank<BAR_ROWS && skill_rows[first+bank].job==skill_rows[first].job;
}
/* Check physical D-pad edges before mixing in stick movement. Retain
   ownership through key-up even if the shoulder is released first. */
static inline int shortcut_input(ShortcutPad *pad,int job,int enabled,
                                 unsigned *buttons){
    const unsigned face[]={SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE};
    const unsigned dir[]={SCE_CTRL_UP,SCE_CTRL_RIGHT,SCE_CTRL_DOWN,SCE_CTRL_LEFT};
    unsigned raw=*buttons,edge=raw&~pad->previous;
    pad->previous=raw;
    pad->consumed&=raw;
    int first=bar_first(job),move=-1;
    if(enabled && (raw&(SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER))){
        int l=!!(raw&SCE_CTRL_LTRIGGER);
        unsigned group=0;
        for(int i=0;i<4;i++){
            if(l || shortcut_page(first,2))group|=face[i];
            if(!l && shortcut_page(first,1))group|=dir[i];
        }
        pad->consumed|=group&raw;
        unsigned chosen=raw&group;
        if((chosen&edge) && !(chosen&(chosen-1))){
            for(int i=0;i<4;i++){
                if(chosen==face[i])move=i+(l?0:8);
                if(chosen==dir[i])move=i+4;
            }
        }
    }
    *buttons=raw&~(pad->consumed|SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER);
    return move<0?-1:first*4+shortcut_order[job][move];
}

