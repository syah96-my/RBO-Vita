/* Standalone native regression test. Uses a temporary file exclusively. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdint.h>
static struct { int fd,flags; char host[512]; } hs[1];
#include "archive_cache.h"
enum { MB=1<<20 };
static unsigned char src[11*MB],dst[11*MB];
static void fetch(unsigned offset,unsigned size,unsigned hits){
    int fd=hs[0].fd;
    assert(lseek(fd,offset,SEEK_SET)==offset);
    ssize_t got=resource_read(0,dst,size);
    unsigned actual=size>sizeof src-offset?sizeof src-offset:size;
    assert(got==actual);
    assert(lseek(fd,0,SEEK_CUR)==offset+actual);
    assert(!memcmp(dst,src+offset,actual));
    memset(dst,0xa5,actual);
    assert(archive_hits==hits);
}
int main(void){
    FILE *f=tmpfile();assert(f);
    for(unsigned i=0;i<sizeof src;i++)src[i]=(i*31u+(i>>16)+(i>>20))&255;
    assert(fwrite(src,1,sizeof src,f)==sizeof src);
    fflush(f);hs[0].fd=fileno(f);hs[0].flags=O_RDONLY;
    strcpy(hs[0].host,"DATA/A.pac");
    fetch(50,9*MB,0);
    fetch(23,2*MB,0);
    fetch(50,9*MB,1);
    assert(archive_saved==PAC_CAP);
    fetch(50,2*MB,2);
    fetch(51,2*MB,2);
    strcpy(hs[0].host,"DATA/B.PAC");
    fetch(51,2*MB,2);
    fetch(51,2*MB,3);
    fetch(51,100,3);
    hs[0].flags=O_RDWR;
    fetch(51,2*MB,3);
    hs[0].flags=O_RDONLY;
    strcpy(hs[0].host,"DATA/SaveData/sample.sv4");
    fetch(51,2*MB,3);fetch(51,2*MB,3);
    strcpy(hs[0].host,"DATA/B.PAC");
    fetch(9*MB,3*MB,3);fetch(9*MB,3*MB,3);
    free(pac.data);pac.data=NULL;
    fetch(51,2*MB,3);
    fclose(f);
    puts("Archive checks passed for offsets, data, cursor, tails, file boundaries, disabled cache and save bypass.");
}

