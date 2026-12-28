/* The EX3 exchange sort only compares the layer byte and slot number.
   Once the guest ranges have been checked for aliasing, move the small
   keys locally and write each output triple once. Keep the last swapped
   triple and the final loop index, which are also visible to the guest. */
static inline void store_part(uint32_t address,uint32_t base,uint32_t key){
    uint32_t i=key&255;
    wr32(address,i);wr32(address+4,base+0x5c*i);wr32(address+8,key);
}
static void order_parts(uint32_t sp,uint32_t base,uint32_t out,uint32_t count_ptr,
                        uint32_t special_ptr){
    uint32_t keys[40],n=0,special=0;
    for(uint32_t i=0,a=base;i<40;i++,a+=0x5c){
        if(!rd32(a+0x34) || !rd32(a+0x38))continue;
        if(rd32(a+0x28)==0xffffu){special=a;continue;}
        keys[n++]=((uint32_t)gmem[a+0x3c]<<8)|i;
    }
    wr32(special_ptr,special);wr32(count_ptr,n);
    cpu.r[EAX]=count_ptr;cpu.r[ECX]=n;cpu.r[EDX]=n-1;
    if(n<=1){
        if(n)store_part(out,base,keys[0]);
        cpu.ZF=n==1;cpu.SF=n==0;cpu.PF=1;cpu.CF=cpu.OF=cpu.AF=0;
        return;
    }
    uint32_t swapped=UINT32_MAX;
    for(unsigned i=0;i+1<n;i++){
        uint32_t k=keys[i];
        for(unsigned j=i+1;j<n;j++){
            uint32_t candidate=keys[j];
            if(candidate<k){swapped=k;keys[j]=k;k=candidate;}
        }
        store_part(out+i*12,base,k);
    }
    store_part(out+(n-1)*12,base,keys[n-1]);
    if(swapped!=UINT32_MAX)store_part(0x24b41c8u,base,swapped);
    wr32(sp+16,n);
    flags_cmp(n-1,n-1);
}
