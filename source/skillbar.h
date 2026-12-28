#pragma once
/* Use the right two thirds of the HUD in either display mode. The
   invisible vertical margin gives fingers more room on the front panel. */
enum { BAR_Y=23, BAR_W=640, BAR_H=36, BAR_MARGIN=12 };
typedef struct { int x,w,job,head,slot; } BarLayout;
static inline BarLayout bar_layout(int wide_mode){
    return wide_mode?(BarLayout){320,640,124,184,114}:
                     (BarLayout){359,484,104,152,83};
}
typedef struct {int job;const char *name,*moves[4];} SkillRow;
#define ROW(job,name,a,ai,ac,b,bi,bc,c,ci,cc,d,di,dc) {job,name,{ac,bc,cc,dc}},
static const SkillRow skill_rows[]={
#include "skills.def"
};
#undef ROW
enum { BAR_ROWS=sizeof skill_rows/sizeof skill_rows[0] };
typedef struct {
    int row,hidden,left,active,age,touching,command_row;
} SkillBar;
static inline int bar_first(int job){
    for(int i=0;i<BAR_ROWS;i++)if(skill_rows[i].job==job)return i;
    return 0;
}
static inline void bar_job(SkillBar *bar,int job){
    if(job==skill_rows[bar->row].job)return;
    bar->row=bar_first(job);
    bar->active=0;
}
static inline void bar_page(SkillBar *bar){
    int job=skill_rows[bar->row].job;
    int n=bar->row+1;
    bar->row=n<BAR_ROWS && skill_rows[n].job==job?n:bar_first(job);
    bar->active=0;
}
/* Only begin a gesture on the front panel's down edge. Require a full
   release after menus and multitouch. Off-bar contacts cannot slide in. */
static inline int bar_hit(SkillBar *bar,int contacts,int x,int y,int wide_mode){
    if(contacts<0)return 0;
    if(!contacts){bar->touching=0;return 0;}
    int held=bar->touching;
    bar->touching=1;
    BarLayout l=bar_layout(wide_mode);
    x-=l.x;y-=BAR_Y;
    if(held || contacts!=1 || y< -BAR_MARGIN || y>=BAR_H+BAR_MARGIN || x<0 || x>=l.w)return 0;
    if(x<l.job)return 1;
    if(x<l.head)return 2;
    return 3+(x-l.head)/l.slot;
}
static inline unsigned bar_dir(int c,int left){
    unsigned f=left?SCE_CTRL_LEFT:SCE_CTRL_RIGHT;
    switch(c){
    case '2':return SCE_CTRL_DOWN;
    case '3':return SCE_CTRL_DOWN|f;
    case '4':return left?SCE_CTRL_RIGHT:SCE_CTRL_LEFT;
    case '6':return f;
    case '8':return SCE_CTRL_UP;
    default:return 0;
    }
}
static inline unsigned bar_button(int c){
    return c=='X'?SCE_CTRL_CROSS:c=='O'?SCE_CTRL_CIRCLE:SCE_CTRL_TRIANGLE;
}
/* Only emit normal P1 inputs. Release held buttons, optionally start
   a cast, roll the directions, then press attack on the last direction.
   Timing is in game frames, independent of video skipping or wall time. */
static inline unsigned shortcut_step(SkillBar *bar,unsigned raw,int move){
    const unsigned cancel=SCE_CTRL_START|SCE_CTRL_SELECT|SCE_CTRL_SQUARE;
    const unsigned used=SCE_CTRL_LEFT|SCE_CTRL_RIGHT|SCE_CTRL_UP|SCE_CTRL_DOWN|
        SCE_CTRL_CROSS|SCE_CTRL_CIRCLE|SCE_CTRL_TRIANGLE;
    if(raw&cancel){bar->active=0;return raw;}
    if(!bar->active){
        if((raw&(SCE_CTRL_LEFT|SCE_CTRL_RIGHT))==SCE_CTRL_LEFT)bar->left=1;
        if((raw&(SCE_CTRL_LEFT|SCE_CTRL_RIGHT))==SCE_CTRL_RIGHT)bar->left=0;
        if(move<0 || move>=BAR_ROWS*4)return raw;
        bar->command_row=move/4;
        bar->active=1+move%4;bar->age=0;
    }
    const char *m=skill_rows[bar->command_row].moves[bar->active-1];
    unsigned b=raw&~used;
    int t=bar->age++;
    if(t<2)return b;
    t-=2;
    if(*m=='T' && m[1]){
        if(t<3)return b|SCE_CTRL_TRIANGLE;
        if(t<7)return b;
        t-=7;m++;
    }
    unsigned dir=0;
    while(m[1]){
        dir=bar_dir(*m,bar->left);
        if(t<2)return b|dir;
        t-=2;
        if(m[0]==m[1]){
            if(t<2)return b;
            t-=2;
        }
        ++m;
    }
    if(t<3)return b|dir|bar_button(*m);
    bar->active=0;
    return b;
}

static inline unsigned bar_step(SkillBar *bar,unsigned raw,int hit){
    return shortcut_step(bar,raw,hit>=3 && hit<=6?bar->row*4+hit-3:-1);
}
