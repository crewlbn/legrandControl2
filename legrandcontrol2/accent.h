// Paleta koloru akcentu (templates/accent.yaml). Bez amber / czerwieni (alarmy).
#pragma once
#include <cstdint>
namespace accent {
static const int N = 7;
static const uint32_t COL[N] = {0x0EA5E9, 0x14B8A6, 0x10B981, 0x818CF8, 0xA78BFA, 0xF472B6, 0xCBD5E1};
static const char *const NAME[N] = {"BŁĘKIT", "TURKUS", "ZIELEŃ", "INDYGO", "FIOLET", "RÓŻ", "GRAFIT"};
}  // namespace accent
