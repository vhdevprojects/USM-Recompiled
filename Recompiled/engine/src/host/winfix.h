// included before guest_d3d9.c on Linux: the two things it takes from windows.h that DXVK's header set does not have
#pragma once
#ifndef _WIN32
#include <pthread.h>
typedef pthread_mutex_t CRITICAL_SECTION;
static inline void InitializeCriticalSection(CRITICAL_SECTION*m){pthread_mutexattr_t a;pthread_mutexattr_init(&a);pthread_mutexattr_settype(&a,PTHREAD_MUTEX_RECURSIVE);pthread_mutex_init(m,&a);}
static inline void EnterCriticalSection(CRITICAL_SECTION*m){pthread_mutex_lock(m);}
static inline void LeaveCriticalSection(CRITICAL_SECTION*m){pthread_mutex_unlock(m);}
unsigned pl_tid(void);
static inline unsigned GetCurrentThreadId(void){return pl_tid();}
static inline unsigned GetWindowThreadProcessId(void*w,unsigned*p){(void)w;(void)p;return 0;}
#ifdef WANT_D3D
#include <windows.h>
#undef THIS_
#undef THIS
#define THIS_ INTERFACE*This,
#define THIS INTERFACE*This
#ifndef IUnknown_QueryInterface
#define IUnknown_QueryInterface(p,a,b) ((p)->lpVtbl->QueryInterface(p,a,b))
#endif
#endif
#ifndef SUCCEEDED
#define SUCCEEDED(r) ((int)(r)>=0)
#endif
#ifndef FAILED
#define FAILED(r) ((int)(r)<0)
#endif
#endif
