#include "mw_sin.h"

/* Quarter-wave sine table for 0..256 (0..pi/2), scaled to 1024 */
static const int16_t s_qsin[65] = {
       0,   25,   50,   75,  100,  125,  150,  175,
     200,  224,  249,  273,  297,  321,  345,  368,
     392,  415,  438,  460,  483,  505,  526,  548,
     569,  590,  610,  630,  649,  668,  687,  706,
     724,  742,  759,  776,  792,  808,  823,  838,
     852,  866,  879,  892,  904,  916,  927,  937,
     947,  957,  966,  974,  982,  989,  995, 1001,
    1006, 1011, 1015, 1018, 1020, 1022, 1023, 1024,
    1024
};

int16_t mw_sin1024(uint32_t phase)
{
    uint32_t p = phase & 1023u;
    int neg = 0;
    if (p >= 512u) {
        p -= 512u;
        neg = 1;
    }
    if (p > 256u) {
        p = 512u - p;
    }
    uint32_t idx = p >> 2;
    uint32_t frac = p & 3u;
    int32_t v0 = s_qsin[idx];
    int32_t v1 = s_qsin[idx + 1];
    int32_t v = v0 + (((v1 - v0) * (int32_t)frac) >> 2);
    return (int16_t)(neg ? -v : v);
}

int16_t mw_cos1024(uint32_t phase)
{
    return mw_sin1024(phase + 256u);
}
