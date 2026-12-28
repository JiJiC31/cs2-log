#pragma once
#include "../core/types.h"
#include <string>

namespace cs2log {

// Render 2480x1400 high-res CS2Log share card using pure Direct2D + DirectWrite + WIC (zero GDI+)
bool ExportMatchShareCardPng(const MatchRecord& m, const std::string& outPath, bool isLight, const HardwareInfo* hw);

} // namespace cs2log
