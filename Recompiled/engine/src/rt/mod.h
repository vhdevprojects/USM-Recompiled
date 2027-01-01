// Small part of the real mod on the translated game. The same source is used for 32 and 64 bit.
#pragma once
#include "rt.h"
void say(const char*f,...);u32 gcall(CPU*c,u32 f,u32 ecx,int n,...);void keys_step(double now,u8*k);double now(void);
extern double t0;
