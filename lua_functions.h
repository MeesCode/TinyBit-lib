#ifndef LUA_FUNCTIONS_H
#define LUA_FUNCTIONS_H

#include "lua/lua.h"
#include "lua/lualib.h"
#include "lua/lauxlib.h"

extern void (*log_func)(const char*);
extern long frame_time;

void lua_setup();

#endif