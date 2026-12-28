/* Common flat sprite depth. At 780, x * 500 / 780 = x * 25 / 39.
   For a normal float input in the guarded range, the exact result is
   normal. Measured in output ULPs its significand is an integer / 39.
   The nearest binary32 midpoint is at least 1/78 ULP away, much more
   than either binary64 rounding error. Preserve the original +0 result. */
static inline float project_780(float x){
    uint32_t u;memcpy(&u,&x,4);
    unsigned e=(u>>23)&255u;
    if(e>=2 && e<=254)return (float)((double)x*(25.0/39.0));
    if(!(u&0x7fffffffu))return 0.0f;
    return (float)((double)x/780.0*500.0+0.0);
}
static inline void project_rectangle(uint32_t d,uint32_t s,double tx,double ty,
                                     double m00,double m01,double m10,double m11){
    /* Source order is top-left, top-right, bottom-left, bottom-right.
       Reuse the horizontal and vertical products along each edge.
       All four corner coordinates were checked finite by the caller.
       Zero products from the depth terms affect at most the sign of
       zero, which is normalized when projecting. */
    double x0=LDF(s),x1=LDF(s+32),y0=LDF(s+4),y1=LDF(s+68);
    double a=x0*m00,b=x1*m00,c=y0*m11,e=y1*m11;
    if(m01==0.0 && m10==0.0){
        float l=(float)(tx+project_780((float)a));
        float r=(float)(tx+project_780((float)b));
        float t=(float)(ty+project_780((float)c));
        float bot=(float)(ty+project_780((float)e));
        STF(d,l);STF(d+4,t);STF(d+32,r);STF(d+36,t);
        STF(d+64,l);STF(d+68,bot);STF(d+96,r);STF(d+100,bot);
    }else{
        double f=y0*m10,g=y1*m10,h=x0*m01,j=x1*m01;
        STF(d,tx+project_780((float)(f+a)));STF(d+4,ty+project_780((float)(c+h)));
        STF(d+32,tx+project_780((float)(f+b)));STF(d+36,ty+project_780((float)(c+j)));
        STF(d+64,tx+project_780((float)(g+a)));STF(d+68,ty+project_780((float)(e+h)));
        STF(d+96,tx+project_780((float)(g+b)));STF(d+100,ty+project_780((float)(e+j)));
    }
    STF(d+8,780.0);STF(d+40,780.0);STF(d+72,780.0);STF(d+104,780.0);
}
