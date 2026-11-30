#include "power.h"

/* Resting LiPo voltage vs charge, trimmed so the 3.30 V cut-off reads 0 %. */
static const struct { int16_t mv; int8_t pct; } curve[] = {
    { 3300, 0 }, { 3500, 5 }, { 3600, 10 }, { 3680, 20 }, { 3740, 30 }, { 3780, 40 },
    { 3820, 50 }, { 3870, 60 }, { 3930, 70 }, { 4000, 80 }, { 4080, 90 }, { 4180, 100 },
};
#define N_CURVE (int)(sizeof(curve) / sizeof(curve[0]))

int battery_percent(int mv)
{
    if (mv <= curve[0].mv) return 0;
    if (mv >= curve[N_CURVE - 1].mv) return 100;
    for (int i = 1; i < N_CURVE; i++) {
        if (mv <= curve[i].mv) {
            int dm = curve[i].mv - curve[i - 1].mv, dp = curve[i].pct - curve[i - 1].pct;
            return curve[i - 1].pct + (mv - curve[i - 1].mv) * dp / dm;
        }
    }
    return 100;
}

void power_init(power_t *p, int mv)
{
    p->mv = (float)mv;
    p->pct = battery_percent(mv);
    p->below = 0;
    p->shutdown = false;
}

void power_update(power_t *p, int mv)
{
    p->mv += 0.25f * ((float)mv - p->mv);
    p->pct = battery_percent((int)p->mv);
    bool low = p->mv > VBAT_ABSENT_MV && p->mv < VBAT_SHUTDOWN_MV;
    p->below = low ? (uint8_t)(p->below < 255 ? p->below + 1 : 255) : 0;
    if (p->below >= VBAT_LOW_COUNT) p->shutdown = true;
}

#ifdef USE_HAL_DRIVER
#include "main.h"

extern ADC_HandleTypeDef hadc1;

int power_read_mv(void)
{
    ADC_ChannelConfTypeDef ch = { .Channel = ADC_CHANNEL_0, .Rank = 1, .SamplingTime = ADC_SAMPLETIME_480CYCLES };
    HAL_ADC_ConfigChannel(&hadc1, &ch);
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 2);
        sum += HAL_ADC_GetValue(&hadc1);
    }
    return (int)(sum * 3300u * 2u / (8u * 4095u));
}
#endif
