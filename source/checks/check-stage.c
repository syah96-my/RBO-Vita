/* Exercise the real pad + touch integration with a simulated front panel.
   No Vita system call, game, or save file required. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum {
#include "masks.h"
};
static int wide=1,stage_active;
static unsigned touch_count,touch_last;
static void dx_set_key(int key,int value){(void)key;(void)value;}
#include "player_job.h"
#include "shortcuts.h"
#define RBO_PANEL_TEST
static int simulated_hit;
static int read_skill_touch(void){int h=simulated_hit;simulated_hit=0;return h;}
#include "touchbar.h"
int main(void){
    MoveGuide g={.index=4};
    unsigned l=SCE_CTRL_LTRIGGER,r=SCE_CTRL_RTRIGGER,x=SCE_CTRL_CROSS;
    assert(!stage_update(0,"BG01.pac"));
    stage_active=stage_update(0,"STAGE01.FOB");
    // No touch device. Cross must not leak and cause a second attack.
    assert(!touch_controls(&g,l|x,128,128,0,0));
    assert(bar.active && touch_last==29 && !bar_visible);
    for(int i=0;i<25;i++)touch_controls(&g,x,128,128,0,0);
    assert(!bar.active && touch_count==1);
    touch_ok=1;
    touch_controls(&g,0,128,128,1,0);
    assert(!bar_visible);
    touch_controls(&g,r|SCE_CTRL_LEFT,128,128,0,0);
    assert(touch_last==35 && !bar.left && bar.active);
    assert(touch_controls(&g,SCE_CTRL_START,128,128,0,0)==SCE_CTRL_START && !bar.active);
    touch_controls(&g,0,128,128,1,0);
    assert(bar_visible);
    simulated_hit=2;
    touch_controls(&g,0,128,128,0,0);
    assert(bar.row==8);
    simulated_hit=3;
    touch_controls(&g,l|SCE_CTRL_SQUARE,128,128,0,0);
    int press,left;
    assert(touch_last==28 && bar_display(&press,&left)==7 && press==1);
    touch_controls(&g,0,128,128,0,0);
    assert(touch_controls(&g,SCE_CTRL_SQUARE,128,128,0,0)==SCE_CTRL_SQUARE);
    assert(!bar.active && bar_display(&press,&left)==8 && !press);
    g.open=1;
    assert(touch_controls(&g,l|x,128,128,0,0)==x && !bar.active);
    g.open=0;
    touch_controls(&g,0,128,128,0,0);
    assert(touch_controls(&g,l|x,128,128,0,1)==x && !bar.active);
    stage_active=stage_update(stage_active,"st_select.Img");
    touch_controls(&g,0,128,128,0,0);
    assert(touch_controls(&g,l|x,128,128,0,0)==x && !bar.active);
    stage_active=stage_update(stage_active,"ARENA50.fob");
    touch_controls(&g,0,128,128,0,0);
    simulated_hit=4;touch_controls(&g,0,128,128,0,0);
    assert(bar.active && touch_last==33);
    const char *room[]={"BG01.pac","DATA02.pac","SE.pac","BGM.pac","orc.fob",
        "result.Img","SYSTEM.Img","Ex3Disc.PAC","BG02.pac"};
    const char *exit_files[]={"Replay00.rp4","Replay.sim","Lobby.IMG","st_select.img"};
    for(int i=0;i<16;i++){
        char file[32];
        snprintf(file,sizeof file,"STAGE%02d.FOB",i);
        stage_active=stage_update(stage_active,exit_files[i%4]);
        touch_controls(&g,0,128,128,0,0);
        assert(!bar.active && !bar_visible && !stage_active);
        stage_active=stage_update(stage_active,i?file:"arena50.FOB");
        touch_controls(&g,l|x,128,128,0,0);
        assert(bar.active && bar_visible && touch_last==29);
        for(unsigned j=0;j<sizeof room/sizeof *room;j++){
            stage_active=stage_update(stage_active,room[j]);
            touch_controls(&g,0,128,128,0,0);
            assert(stage_active && bar_visible);
            if(!j)assert(bar.active);
        }
        for(int j=0;j<25;j++)touch_controls(&g,0,128,128,0,0);
        touch_controls(&g,r|SCE_CTRL_LEFT,128,128,0,0);
        assert(bar.active && touch_last==35);
    }
    puts("15 stages and Arena passed room changes and menu exits.");
    puts("Pad and touch integration passed for hidden HUD, absent panel, page restore, cancellation, guide, Novice, menus and stages.");
}
