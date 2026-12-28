/* Native nonblocking queue test. Keep the first snapshot in flight while
   the producer submits a burst, and verify ordering across counter wrap. */
#include <assert.h>
#include <limits.h>
#include <string.h>
#include "log_queue.h"
int main(void){
    log_sent=log_done=UINT_MAX-2;
    for(unsigned j=0;j<1000;j++){
        for(unsigned i=0;i<LOG_SLOTS;i++){
            LogRecord record={0};
            log_add(&record,"[PLAY] batch=%u ",j);
            log_add(&record,"index=%u\n",i);
            assert(log_push(&record));
        }
        LogRecord saved=*log_peek();
        for(int k=0;k<5;k++)assert(!log_push(&saved));
        assert(!memcmp(&saved,log_peek(),sizeof saved));
        for(unsigned i=0;i<LOG_SLOTS;i++){
            char want[128];
            int n=snprintf(want,sizeof want,"[PLAY] batch=%u index=%u\n",j,i);
            LogRecord *r=log_peek();
            assert(r && r->size==(unsigned)n && !strcmp(r->text,want));
            log_complete();
        }
        assert(!log_peek());
    }
    assert(log_skipped==5000);
    puts("8000 records in order, 5000 excess records skipped without overwriting, counter wrap passed.");
}
