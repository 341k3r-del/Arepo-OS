#pragma once

#include <stdint.h>

namespace arepo::boot_splash
{

void begin();
void progress(uint8_t percent, const char* stage, bool ok = true);
void finish();

} // namespace arepo::boot_splash
