#pragma once
/* A D-pad gesture owns both axes, including the neutral axis of a
   cardinal direction. Stick drift must not add another direction. */
static inline unsigned pad_directions(unsigned b,int x,int y){
    if(!(b&(SCE_CTRL_UP|SCE_CTRL_DOWN|SCE_CTRL_LEFT|SCE_CTRL_RIGHT))){
        if(x<65)b|=SCE_CTRL_LEFT;
        if(x>190)b|=SCE_CTRL_RIGHT;
        if(y<65)b|=SCE_CTRL_UP;
        if(y>190)b|=SCE_CTRL_DOWN;
    }
    return b;
}
static inline void pad_keys(unsigned b,const unsigned *map){
    static const unsigned mask[]={SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,
        SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE,SCE_CTRL_START};
    for(int i=0;i<9;i++)dx_set_key(map[i],b&mask[i]);
    dx_set_key(1,b&SCE_CTRL_SELECT);
}
/* Require a return to center between gestures. Ignore invalid (0,0)
   samples. Remember the current class across opens. */
typedef struct { int armed,open,index; } MoveGuide;
static inline void guide_input(MoveGuide *g,int x,int y){
    if(x>=78 && x<=178 && y>=78 && y<=178){g->armed=1;return;}
    if(!g->armed)return;
    if(x>=65 && x<=190 && y<=45)g->open=1;
    else if(x>=65 && x<=190 && y>=210)g->open=0;
    else if(g->open && y>=65 && y<=190 && (x<=45 || x>=210))
        g->index=(g->index+(x<=45?5:1))%6;
    else return;
    g->armed=0;
}
