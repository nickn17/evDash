// Run: c++ -std=c++11 -Wall -Wextra -pedantic tests/test_psa_soh.cpp -o /tmp/test-psa-soh && /tmp/test-psa-soh
#include "../src/PsaSoh.h"
#include <assert.h>
#include <initializer_list>

int main()
{
  for (bool bmsFirst : {true, false})
  {
    float headline = -1, bms = -1, d426 = -1;
    const char *first = bmsFirst ? "62D86001060B" : "62D4260640000005B40000";
    const char *second = bmsFirst ? "62D4260640000005B40000" : "62D86001060B";
    assert(applyPsaSohResponse(first, strlen(first), headline, bms, d426));
    if (!bmsFirst) assert(headline == -1 && bms == -1);
    assert(applyPsaSohResponse(second, strlen(second), headline, bms, d426));
    assert(headline == 96.6875f && bms == headline && d426 == 91.25f);
    // BMS recalibration can rise, and the D426 table must not latch a minimum.
    assert(applyPsaSohResponse("62D860010619", 12, headline, bms, d426));
    assert(headline == 97.5625f && bms == headline && d426 == 91.25f);
    assert(!applyPsaSohResponse("62D8600106", 10, headline, bms, d426));
    assert(!applyPsaSohResponse("62D86001ZZZZ", 12, headline, bms, d426));
    assert(!applyPsaSohResponse("62D860010800", 12, headline, bms, d426));
    assert(!applyPsaSohResponse("62D4260000FFFF", 14, headline, bms, d426));
    assert(headline == 97.5625f && d426 == 91.25f);
    assert(applyPsaSohResponse("62D860010675", 12, headline, bms, d426));
    assert(headline == 100 && bms == 100 && d426 == 91.25f);
  }
}
