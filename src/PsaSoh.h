#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Pure decode used by the car parser and host regression tests. D426's
// /16 representation has unverified semantics; it never supplies pack SoH.
inline bool psaSohWord(const char *text, uint16_t &word)
{
  word = 0;
  for (size_t i = 0; i < 4; ++i)
  {
    const char c = text[i];
    const int digit = c >= '0' && c <= '9' ? c - '0'
                    : c >= 'A' && c <= 'F' ? c - 'A' + 10
                    : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (digit < 0) return false;
    word = static_cast<uint16_t>((word << 4) | digit);
  }
  return true;
}

inline bool applyPsaSohResponse(const char *response, size_t length,
                                float &headline, float &bmsSoh,
                                float &unverifiedD426Minimum)
{
  if (length == 12 && strncmp(response, "62D860", 6) == 0)
  {
    uint16_t word;
    if (!psaSohWord(response + 8, word)) return false;
    float value = word / 16.0f;
    if (value > 110) return false;
    // Same young-pack display ceiling as the app. Retain no running minimum.
    if (value > 100) value = 100;
    bmsSoh = headline = value;
    return true;
  }
  if (length < 10 || (length - 6) % 4 != 0 ||
      strncmp(response, "62D426", 6) != 0) return false;
  float minimum = -1;
  for (size_t offset = 6; offset + 4 <= length; offset += 4)
  {
    uint16_t word;
    if (!psaSohWord(response + offset, word)) return false;
    if (word == 0 || word == 0xffff) continue;
    const float value = word / 16.0f;
    if (minimum < 0 || value < minimum) minimum = value;
  }
  if (minimum < 0) return false;
  unverifiedD426Minimum = minimum;
  return true;
}
