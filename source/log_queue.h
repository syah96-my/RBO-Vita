#pragma once
#include <stdatomic.h>
#include <stdarg.h>
#include <stdio.h>
/* Gameplay formats a complete record. Only the writer waits on storage.
   The producer never waits for a slot and never overwrites an in-flight
   record. Fatal diagnostics still use the normal synchronous path. */
typedef struct { char text[1536]; unsigned size; } LogRecord;
enum { LOG_SLOTS=8 };
static LogRecord log_slots[LOG_SLOTS];
static atomic_uint log_sent,log_done,last_write_us;
static unsigned log_skipped;
static void log_add(LogRecord *r,const char *fmt,...){
    size_t remain=sizeof r->text-r->size;
    va_list ap;va_start(ap,fmt);
    int n=vsnprintf(r->text+r->size,remain,fmt,ap);
    va_end(ap);
    if(n>=0 && (size_t)n<remain)r->size+=(unsigned)n;
}
static int log_push(const LogRecord *r){
    unsigned s=atomic_load_explicit(&log_sent,memory_order_relaxed);
    if(s-atomic_load_explicit(&log_done,memory_order_acquire)>=LOG_SLOTS){
        ++log_skipped;return 0;
    }
    log_slots[s%LOG_SLOTS]=*r;
    atomic_store_explicit(&log_sent,s+1,memory_order_release);
    return 1;
}
static LogRecord *log_peek(void){
    unsigned d=atomic_load_explicit(&log_done,memory_order_relaxed);
    if(d==atomic_load_explicit(&log_sent,memory_order_acquire))return NULL;
    return &log_slots[d%LOG_SLOTS];
}
static void log_complete(void){
    atomic_fetch_add_explicit(&log_done,1,memory_order_release);
}
