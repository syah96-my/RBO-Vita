#pragma once
/* EX3 uses consecutive XYZRHW / diffuse / specular / UV vertices.
   Both strip triangles contain points 1 and 2. If those points lie
   outside the same viewport edge, check the two remaining points for
   a fully clipped triangle. Let tri_setup handle partial strips. */
typedef struct {float x,y;} StripPoint;
static inline int strip_quad(StripPoint *p,uint32_t vp,uint32_t idxp){
    if(!idxp || idxp>MEM_SIZE-8 || vp>MEM_SIZE-128)return 0;
    const uint16_t standard[4]={0,1,2,3};
    if(memcmp(gmem+idxp,standard,sizeof standard))return 0;
    #pragma GCC unroll 4
    for(int i=0;i<4;i++)memcpy(&p[i],gmem+vp+32*i,sizeof *p);
    if((p[1].x<=0 && p[2].x<=0 && (p[0].x<=0 || p[3].x<=0)) ||
       (p[1].x>=640 && p[2].x>=640 && (p[0].x>=640 || p[3].x>=640)) ||
       (p[1].y<=0 && p[2].y<=0 && (p[0].y<=0 || p[3].y<=0)) ||
       (p[1].y>=480 && p[2].y>=480 && (p[0].y>=480 || p[3].y>=480)))return 0;
    float a=edge(p[0].x,p[0].y,p[1].x,p[1].y,p[2].x,p[2].y);
    float b=edge(p[2].x,p[2].y,p[1].x,p[1].y,p[3].x,p[3].y);
    if(a>0 && b>0)return 1;
    if(a<0 && b<0)return -1;
    return 0;
}
