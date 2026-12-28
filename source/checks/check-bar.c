/* Test with the target controller masks and the actual shortcut table. */
#include <stdio.h>
#include <assert.h>
#include <string.h>
enum {
#include "masks.h"
};
#include "skillbar.h"
static int wide;
static BarLayout l;
static int locate(SkillBar*b,int x,int y){
    assert(!bar_hit(b,0,0,0,wide));
    return bar_hit(b,1,x,y,wide);
}
static int press(SkillBar*b,int slot){
    return locate(b,l.x+l.head+l.slot*slot+l.slot/2,BAR_Y+18);
}
static unsigned key(int c,int left){
    switch(c){
    case 'X':return 0x4000;
    case 'O':return 0x2000;
    case 'T':return 0x1000;
    case '2':return 0x40;
    case '3':return left?0xc0:0x60;
    case '4':return left?0x20:0x80;
    case '6':return left?0x80:0x20;
    case '8':return 0x10;
    default:assert(0);
    }
    return 0;
}
int main(void){
    SkillBar b={0};
    assert(BAR_ROWS==10);
    for(wide=0;wide<=1;wide++){
    l=bar_layout(wide);
    // Screen coordinates are measured independently of the layout header.
    int limits[2][7]={{359,463,511,594,677,760,843},{320,444,504,618,732,846,960}};
    for(int y=0;y<544;y++)for(int x=0;x<960;x++){
        int want=0;
        if(y>=11 && y<71)for(int tile=0;tile<6;tile++)
            if(x>=limits[wide][tile] && x<limits[wide][tile+1])want=tile+1;
        assert(locate(&b,x,y)==want);
    }
    assert(!locate(&b,570,501)); // prior shortcut location
    assert(!bar_hit(&b,1,580,41,wide));
    assert(!bar_hit(&b,0,0,0,wide));
    assert(!bar_hit(&b,2,590,41,wide) && !bar_hit(&b,1,590,41,wide));
    assert(!bar_hit(&b,0,0,0,wide));
    for(int job=0;job<6;job++){
        bar_job(&b,job);
        int first=bar_first(job);assert(b.row==first);
        do{
            assert(skill_rows[b.row].job==job);
            bar_page(&b);
        }while(b.row!=first);
    }
    for(int row=0;row<BAR_ROWS;row++)for(int slot=0;slot<4;slot++)for(int left=0;left<2;left++){
        b=(SkillBar){.row=row};
        const char*m=skill_rows[row].moves[slot];
        int hit=press(&b,slot);assert(hit==slot+3);
        unsigned f=left?0x80:0x20;
        unsigned expected[40]={0};int i=2;
        if(*m=='T' && m[1]){expected[i]=expected[i+1]=expected[i+2]=0x1000;i+=7;m++;}
        int n=strlen(m);
        for(int k=0;k<n-1;k++){
            unsigned dir=key(m[k],left);
            expected[i++]=dir;expected[i++]=dir;
            if(m[k]==m[k+1])i+=2;
        }
        unsigned end=key(m[n-1],left)|(n>1?key(m[n-2],left):0);
        expected[i]=expected[i+1]=expected[i+2]=end;
        for(int frame=0;frame<40;frame++){
            bar_job(&b,skill_rows[row].job);
            unsigned raw=frame==0?(f|0x4000):0;
            if(frame)hit=bar_hit(&b,1,585,41,wide);
            unsigned actual=bar_step(&b,raw,hit);
            assert(actual==expected[frame]);
        }
        assert(!b.active);
        assert(bar_step(&b,0x2000,0)==0x2000);
        for(int k=0;k<3;k++){
            unsigned stop=k==0?SCE_CTRL_START:k==1?SCE_CTRL_SELECT:SCE_CTRL_SQUARE;
            bar_step(&b,0,press(&b,slot));assert(b.active);
            assert(bar_step(&b,stop,0)==stop && !b.active);
        }
    }
    }
    puts("Checked 1,044,480 pixels across wide and 4:3, including the original bottom controls.");
    puts("40 commands, both facings, 40 frames per case matched. All 480 cancellations passed.");
    puts("Checked contact bounds, drag-in, held touch, multitouch, release, class and page cycling.");
}
