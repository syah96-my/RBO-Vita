#pragma once
#include <string.h>
#include <strings.h>
static inline int stage_script(const char *file){
    return (strlen(file)==11 && !strncasecmp(file,"stage",5) &&
        file[5]>='0' && file[5]<='9' && file[6]>='0' && file[6]<='9' &&
        !strcasecmp(file+7,".fob")) || !strcasecmp(file,"arena50.fob");
}
/* Keep combat controls across room/background swaps and streamed audio.
   SYSTEM and RESULT images can be preloaded while entering a stage. */
static inline int stage_update(int active,const char *file){
    if(stage_script(file))return 1;
    if(!strcasecmp(file,"lobby.img") || !strcasecmp(file,"st_select.img") ||
       !strcasecmp(file,"caution01.img") || !strcasecmp(file,"caution02.img") ||
       !strcasecmp(file,"replay.sim") ||
       (!strncasecmp(file,"replay",6) && strlen(file)==12 && !strcasecmp(file+8,".rp4")))
        return 0;
    return active;
}
/* Only recognize the player's own model file, independent of case
   or path separator. NPCs, enemies and save filenames aren't signals. */
static inline int player_job(const char *path){
    static const char *jobs[]={"swordman","archer","magician","acolyte","thief","merchant","novice"};
    const char *part[4]={0,0,0,path};
    for(const char *p=path;*p;p++)if(*p=='/' || *p=='\\'){
        part[0]=part[1];part[1]=part[2];part[2]=part[3];part[3]=p+1;
    }
    if(!part[0] || part[1]-part[0]!=6 || strncasecmp(part[0],"chara",5) ||
       part[2]-part[1]!=7 || strncasecmp(part[1],"player",6))return -1;
    size_t len=part[3]-part[2]-1;
    if(len<3 || strlen(part[3])!=len+4 || strncasecmp(part[2],part[3],len) ||
       strcasecmp(part[3]+len,".fob") || part[3][len-2]!='_' ||
       !strchr("fFmM",part[3][len-1]))return -1;
    for(int i=0;i<7;i++)
        if(strlen(jobs[i])==len-2 && !strncasecmp(part[3],jobs[i],len-2))return i;
    return -1;
}
