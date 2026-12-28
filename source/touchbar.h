#pragma once
#ifndef RBO_PANEL_TEST
#include <psp2/touch.h>
#endif
#include "shortcuts.h"
static ShortcutPad shortcut_pad;
static SkillBar bar={.touching=1};
static int touch_ok,origin_x,origin_y,range_x=1920,range_y=1088;
static int bar_visible;
#ifndef RBO_PANEL_TEST
extern int bar_ready(void);
static void touch_start(void){
    SceTouchPanelInfo p={0};
    int ready=sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
    touch_ok=ready>=0 && bar_ready();
    if(sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT,&p)>=0 &&
       p.maxDispX-p.minDispX>=959 && p.maxDispY-p.minDispY>=543){
        origin_x=p.minDispX;origin_y=p.minDispY;
        range_x=p.maxDispX-origin_x+1;range_y=p.maxDispY-origin_y+1;
    }
    fprintf(stderr,"[TOUCH] start=%d panel=%dx%d origin=%d,%d\n",ready,range_x,range_y,origin_x,origin_y);
}
static int read_skill_touch(void){
    SceTouchData data={0};
    if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1)<=0)return 0;
    int x=(data.report[0].x-origin_x)*960/range_x;
    int y=(data.report[0].y-origin_y)*544/range_y;
    return bar_hit(&bar,data.reportNum,x,y,wide);
}
#endif
static void close_bar(void){
    bar_visible=bar.active=0;bar.touching=1;
}
static unsigned touch_controls(MoveGuide *guide,unsigned b,int lx,int ly,int down,int novice){
    static int force,was_stage;
    int stage=stage_active;
    if(stage!=was_stage){
        bar.left=force=0;close_bar();was_stage=stage;
    }
    if(down){
        if(stage)bar.hidden=!bar.hidden;
        else force=!force;
    }
    bar_job(&bar,guide->index);
    int enabled=!novice && !guide->open && (stage || force);
    int move=shortcut_input(&shortcut_pad,guide->index,enabled,&b);
    b=pad_directions(b,lx,ly);
    if(!enabled){close_bar();return b;}
    bar_visible=touch_ok && (!stage || !bar.hidden);
    if(!bar_visible)bar.touching=1;
    int hit=bar_visible?read_skill_touch():0;
    if(!bar.active && move<0){
        if(hit==1){
            guide->index=(guide->index+1)%6;
            bar_job(&bar,guide->index);
        }else if(hit==2)bar_page(&bar);
        else if(hit>=3)move=bar.row*4+hit-3;
    }
    if(move>=0 && !bar.active && !(b&(SCE_CTRL_SQUARE|SCE_CTRL_START|SCE_CTRL_SELECT))){
        ++touch_count;
        touch_last=move;
    }
    return shortcut_step(&bar,b,move);
}
int bar_display(int *pressed,int *left){
    *pressed=bar.active;*left=bar.left;
    return bar_visible?(bar.active?bar.command_row:bar.row):-1;
}

