#include <assert.h>
#include <stdio.h>
#include <string.h>
enum {
#include "masks.h"
};
static void dx_set_key(int key,int value){(void)key;(void)value;}
#include "shortcuts.h"
#include "player_job.h"

int main(void){
    const int order[][12]={{0,1,2,3},{4,5,6,7},{8,9,10,11,12,13,14,15,16,17,18,19},
        {24,20,21,22,23,25,26,27},{29,30,28,31,32,33,34,35},{37,36,38,39}};
    const int lengths[]={4,4,12,8,8,4};
    const unsigned buttons[]={0x4000,0x2000,0x8000,0x1000,16,32,64,128,0x4000,0x2000,0x8000,0x1000};
    const char *names[]={"SWORDMAN","ARCHER","MAGICIAN","ACOLYTE","THIEF","MERCHANT","NOVICE"};
    for(int i=0;i<7;i++)for(int j=0;j<2;j++){
        char file[128],sex=j?'F':'M';
        snprintf(file,sizeof file,".\\DATA\\CHARA\\PLAYER\\%s_%c\\%s_%c.FOB",names[i],sex,names[i],sex);
        assert(player_job(file)==i);
    }
    assert(player_job("data/chara/player/thief_f/Thief_F.fob")==4);
    assert(player_job("data/chara/enemy/thief_f/thief_f.fob")==-1);
    assert(player_job("data/chara/player/thief_f/thief_m.fob")==-1);
    assert(player_job("data/SaveData/chr_data01.sv4")==-1);
    puts("14 class/gender filenames, mixed path case and unrelated assets passed.");
    assert(stage_script("STAGE01.FOB") && stage_script("stage15.fob") && stage_script("ARENA50.FOB"));
    assert(!stage_script("STAGEXY.FOB") && !stage_script("BGM.pac") && !stage_script("arenaInfo.fob"));
    unsigned tested=0;
    for(int job=0;job<6;job++)for(int k=0;k<lengths[job];k++)
    for(int page=0;page<lengths[job]/4;page++)for(int left=0;left<2;left++){
        SkillBar b={.row=bar_first(job)+page,.left=left},ref={.row=order[job][k]/4,.left=left};
        ShortcutPad p={0};
        unsigned trigger=k<4?SCE_CTRL_LTRIGGER:SCE_CTRL_RTRIGGER;
        for(int frame=0;frame<40;frame++){
            unsigned raw=buttons[k]|(frame<3?trigger:0);
            int move=shortcut_input(&p,job,1,&raw);
            assert(!raw && move==(frame?-1:order[job][k]));
            unsigned actual=shortcut_step(&b,raw,move);
            unsigned wanted=bar_step(&ref,0,frame?0:3+order[job][k]%4);
            assert(actual==wanted && b.row==bar_first(job)+page && b.left==left);
            if(b.active)assert(b.command_row==ref.row);
        }
        assert(!b.active);
        unsigned raw=0;
        assert(shortcut_input(&p,job,1,&raw)==-1);
        raw=buttons[k]|trigger;
        assert(shortcut_input(&p,job,1,&raw)==order[job][k]);
        tested++;
    }
    ShortcutPad p={0};
    unsigned raw=SCE_CTRL_RTRIGGER;
    assert(shortcut_input(&p,4,1,&raw)==-1 && pad_directions(raw,0,128)==SCE_CTRL_LEFT);
    raw=SCE_CTRL_RTRIGGER|SCE_CTRL_UP|SCE_CTRL_LEFT;
    assert(shortcut_input(&p,4,1,&raw)==-1 && !raw);
    raw=0;shortcut_input(&p,4,1,&raw);
    raw=SCE_CTRL_RTRIGGER|SCE_CTRL_RIGHT;
    assert(shortcut_input(&p,0,1,&raw)==-1 && raw==SCE_CTRL_RIGHT);
    raw=SCE_CTRL_LTRIGGER|SCE_CTRL_CROSS;
    assert(shortcut_input(&p,0,0,&raw)==-1 && raw==SCE_CTRL_CROSS);
    assert(!strcmp(skill_rows[0].moves[0],"236O") && !strcmp(skill_rows[7].moves[1],"236O"));
    printf("All 40 pad moves matched touch in both directions (%u page/facing cases). Hold, re-arm, diagonal, stick and menu tests passed.\n",tested);
}
