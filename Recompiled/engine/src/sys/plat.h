// The few things that differ between the systems
#pragma once
#include "sys.h"
int pl_map(u32 at,u32 n);                  // fixed guest memory, zeroed, read and write
int pl_reserve(u32 at,u32 n);int pl_commit(u32 at,u32 n);
u32 pl_uptime_ms(void);u64 pl_ns(void);u64 pl_unix100ns(void);    // monotonic; UTC as FILETIME
void pl_sleep(u32 ms);void pl_sleep_until(u64 ns);/* time of pl_ns, precise to less than 1 ms */void pl_yield(void);u32 pl_tid(void);int pl_ncpu(void);
typedef struct PLM PLM;typedef struct PLC PLC;
PLM*pl_mutex(void);void pl_lock(PLM*);void pl_unlock(PLM*);PLC*pl_cond(void);void pl_wait(PLC*,PLM*,u32 ms);void pl_wake(PLC*);// wakes all
int pl_thread(void(*f)(void*),void*a);
typedef intptr_t PLF;                      // files; -1 = none
PLF pl_open(const char*p,int rd,int wr,int mode);// mode as CreateFile: 1 new 2 create always 3 existing 4 open always 5 truncate
int pl_read(PLF,void*,u32 n,i64 at);int pl_write(PLF,const void*,u32 n,i64 at);// at<0: at the file position
i64 pl_seek(PLF,i64,int how);i64 pl_size(PLF);int pl_trunc(PLF,i64);void pl_close(PLF);
typedef struct{char name[260];u64 size,mtime,atime,ctime;int dir,ro;}PLD;
int pl_list(const char*dir,void(*f)(void*,const PLD*),void*u);int pl_stat(const char*p,PLD*d);
int pl_mkdir(const char*);int pl_rmdir(const char*);int pl_del(const char*);u64 pl_diskfree(const char*,u64*total);
void pl_local(i64 unix_s,int o[8]);        // y m wday d h min s isdst
void*lib_near(const char*name);void*pl_lib(const char*name);void*pl_sym(void*,const char*);

int pl_own(const char*p);// before writing to p: 1 = go on
