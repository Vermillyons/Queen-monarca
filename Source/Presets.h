#pragma once
#include <array>

namespace qm
{
struct Preset { const char* group; const char* name; std::array<float, 9> v; };
// input, threshold, attack, release, filter, drive, weight, makeup, mix
inline const std::array<Preset, 16> presets { {
    { "Vocals",  "Modern R&B",            {  2, -24, 4, 4,  90, 20,  40, 6,   100 } },
    { "Vocals",  "Dark Alternative Vocal",{  4, -28, 4, 2,  70, 48,  85, 9.5f,85 } },
    { "Vocals",  "Vintage Warmth",        {  3, -20, 2, 2,  40, 42,  90, 4,   100 } },
    { "Vocals",  "Smooth Lead",           {  2, -22, 3, 3,  80, 24,  55, 5,   100 } },
    { "Vocals",  "Aggressive Vocal",      {  8, -32, 5, 5, 110, 62,  45, 14,  80 } },
    { "Vocals",  "Vocal Presence",        {  1, -20, 4, 3, 130, 16,  20, 4,   100 } },
    { "Vocals",  "Intimate Vocal",        {  3, -30, 2, 2,  60, 22,  80, 10.5f,100 } },
    { "Drums",   "Punchy Drums",          {  3, -20, 1, 4,  80, 28,  70, 5,   70 } },
    { "Drums",   "Vintage Drum Bus",      {  5, -24, 2, 3,  60, 52, 100, 7.5f,75 } },
    { "Drums",   "Tight Kick",            {  2, -18, 2, 5,  40, 30,  60, 4,   100 } },
    { "Drums",   "Snappy Snare",          {  3, -22, 1, 5, 120, 34,  40, 6,   85 } },
    { "Mix bus", "Analog Glue",           {  1, -14, 1, 2, 100, 18,  45, 2,   100 } },
    { "Mix bus", "Warm Mix Bus",          {  1, -12, 1, 1,  90, 26,  75, 1.5f,100 } },
    { "Mix bus", "Subtle Tape",           {  0,  -8, 2, 1,  60, 32,  50, 0.5f,100 } },
    { "Mix bus", "Console Colour",        {  4, -12, 2, 3,  80, 40,  60, 1.5f,100 } },
    { "Mix bus", "Clean Master",          {  0, -10, 1, 1, 120,  5,   0, 1,   100 } },
} };
inline const std::array<const char*, 9> presetIds { "input", "threshold", "attack", "release", "filter", "drive", "weight", "makeup", "mix" };
} // namespace qm
