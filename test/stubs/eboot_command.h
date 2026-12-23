#pragma once
#include <stdint.h>
enum { ACTION_COPY_RAW = 1 };
struct eboot_command { uint32_t action; uint32_t args[29]; };
extern eboot_command staged;
extern bool isStaged;
inline void eboot_command_write(eboot_command *c) { staged = *c; isStaged = true; }
