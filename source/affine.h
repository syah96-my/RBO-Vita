/* Included by core/hooks.c. Only handle non-overlapping, finite transforms
   with exactly the sparse layout below. Preserve zero signs, double
   intermediates, operation order and rounding at the output of each dot. */
static inline int finite32(uint32_t bits){
    return (bits&0x7fffffffu)<0x7f800000u;
}
static int diagonal_affine(uint32_t A,uint32_t B,uint32_t D){
    if((D-A+63u)<127u || (D-B+63u)<127u)return 0;
    uint32_t a[16],b[16];
    memcpy(a,gmem+A,64);memcpy(b,gmem+B,64);
    if((a[1]|a[2]|a[3]|a[4]|a[6]|a[7]|a[8]|a[9]|a[11]|
        b[2]|b[3]|b[6]|b[7]|b[8]|b[9]|b[11]) ||
        a[15]!=0x3f800000u || b[15]!=0x3f800000u)return 0;
    if(!(finite32(a[0]) & finite32(a[5]) & finite32(a[10]) &
         finite32(a[12]) & finite32(a[13]) & finite32(a[14]) &
         finite32(b[0]) & finite32(b[1]) & finite32(b[4]) & finite32(b[5]) &
         finite32(b[10]) & finite32(b[12]) & finite32(b[13]) & finite32(b[14])))return 0;
    /* Unit scale leaves the basis unchanged. For these finite operands,
       adding +0.0 to a product changes only the sign of a negative zero. */
    if(a[0]==0x3f800000u && a[5]==a[0] && a[10]==a[0]){
        b[0]=b[0]==0x80000000u?0:b[0];
        b[1]=b[1]==0x80000000u?0:b[1];
        b[4]=b[4]==0x80000000u?0:b[4];
        b[5]=b[5]==0x80000000u?0:b[5];
        b[10]=b[10]==0x80000000u?0:b[10];
        memcpy(gmem+D,b,48);
        /* For pure translations the nonzero terms are float inputs
           added in binary64. Keep the original order for signed zeros. */
        if(a[12]!=0x80000000u && a[13]!=0x80000000u && a[14]!=0x80000000u){
            STF(D+48,LDF(A+48)+LDF(B+48));
            STF(D+52,LDF(B+52)+LDF(A+52));
            STF(D+56,LDF(A+56)+LDF(B+56));
            wr32(D+60,0x3f800000u);
            goto finished;
        }
    }else{
    double x=LDF(A),y=LDF(A+20),z=LDF(A+40);
    STF(D,   x*LDF(B)+0.0);
    STF(D+4, y*LDF(B+4)+0.0);
    wr32(D+8, a[10]&b[0]&a[14]&b[1]&0x80000000u);
    wr32(D+12,0);
    STF(D+16,x*LDF(B+16)+0.0);
    STF(D+20,y*LDF(B+20)+0.0);
    wr32(D+24,a[10]&b[4]&a[14]&b[5]&0x80000000u);
    wr32(D+28,0);wr32(D+32,0);wr32(D+36,0);
    STF(D+40,z*LDF(B+40)+0.0);wr32(D+44,0);
    }
    double x=LDF(A),y=LDF(A+20),z=LDF(A+40);
    double u=LDF(B+48),v=LDF(B+52),w=LDF(B+56);
    STF(D+48,((0.0*v+LDF(A+48))+0.0*w)+u*x);
    STF(D+52,((y*v+u*0.0)+LDF(A+52))+0.0*w);
    STF(D+56,((v*0.0+LDF(A+56))+z*w)+u*0.0);
    wr32(D+60,0x3f800000u);
finished:;
#ifdef CHECK_AFFINE
    uint8_t fast[64];memcpy(fast,gmem+D,64);
    mm4_native(A,B,D);
    if(memcmp(fast,gmem+D,64)){
        fprintf(stderr,"matrix mismatch at %08x\n",D);abort();
    }
    static unsigned checked;
    if((++checked%100000)==1)fprintf(stderr,"matrix check %u\n",checked);
#endif
    return 1;
}


/* Project with one shared scale for flat sprites. For ordinary, finite
   results, the two evaluation orders each round twice in binary64. They
   can differ by a few low bits. Retain the original division whenever
   the binary32 result might depend on those bits. There are 29 extra
   fraction bits, so a rounding midpoint has low bits 0x10000000.
   Guard 16 ULPs on both sides, and exclude tiny/huge results and NaNs. */
static inline __attribute__((always_inline)) float sprite_coord(float x,double scale,double w){
    double scaled=(double)x*scale;
    uint64_t bits;memcpy(&bits,&scaled,8);
    uint32_t exponent=(uint32_t)(bits>>52)&2047u;
    uint32_t tail=(uint32_t)bits&0x1fffffffu;
    if(exponent-903u>240u || tail-0x0ffffff0u<=32u)
        return (float)((double)x/w*500.0+0.0);
    return (float)scaled;
}
