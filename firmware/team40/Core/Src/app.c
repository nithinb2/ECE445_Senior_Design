#include "app.h"

#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "cadence.h"
#include "console.h"
#include "control.h"
#include "imu.h"
#include "main.h"
#include "music.h"
#include "oled.h"
#include "player.h"
#include "power.h"
#include "ui.h"

extern I2S_HandleTypeDef hi2s2;

#define IMU_POLL_MS   20u
#define CADENCE_MS    250u
#define UI_MS         500u

static cadence_t cad;
static power_t pwr;
static ui_state_t ui;
static uint32_t t_imu, t_cad, t_ui, t_led;
static uint32_t fault_sum;
static bool ui_dirty;

static void splash(const char *l1, const char *l2)
{
    gfx_t *g = oled_fb();
    gfx_clear(g);
    gfx_text(g, (128 - gfx_text_width(l1)) / 2, 20, l1);
    gfx_text(g, (128 - gfx_text_width(l2)) / 2, 34, l2);
    oled_commit();
    while (oled_ok() && oled_busy()) oled_task();
}

static const char *yes(bool ok)
{
    return ok ? "ok" : "FAIL";
}

void app_init(void)
{
    HAL_GPIO_WritePin(IMU_CS_GPIO_Port, IMU_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
    console_init();
    printf("\r\n==== Team 40 cadence player ====\r\n");

    bool oled = oled_init();
    splash("TEAM 40", "starting...");
    bool imu = imu_init();
    cadence_init(&cad, CAD_FS_NOMINAL);
    int mv = power_read_mv();
    power_init(&pwr, mv);
    bool lib = music_init();
    control_init();
    buttons_start();

    printf("oled     %s\r\n", yes(oled));
    printf("imu      %s\r\n", yes(imu));
    if (lib) printf("library  ok, %d tracks\r\n", music_index()->count);
    else printf("library  FAIL: %s\r\n", music_error());
    printf("battery  %d mV, %d%%\r\n", mv, pwr.pct);
    printf("PLAY starts music. Type help for UART commands.\r\n");
    ui_dirty = true;
}

void control_print_imu(void)
{
    const imu_stats_t *s = imu_stats();
    char r[16];
    unsigned rate = (unsigned)(s->rate_hz * 100.0f + 0.5f) % 100000u;
    snprintf(r, sizeof(r), "%u.%02u", rate / 100, rate % 100);
    printf("imu ok=%d samples=%lu rate=%s raw=%d,%d,%d overflows=%lu clipped=%lu invalid=%lu comm=%lu reinit=%lu\r\n",
           s->ok, (unsigned long)s->samples, s->rate_hz > 0 ? r : "?", s->raw[0], s->raw[1], s->raw[2],
           (unsigned long)s->overflows, (unsigned long)s->clipped, (unsigned long)s->invalid,
           (unsigned long)s->comm_errors, (unsigned long)s->reinits);
    printf("cadence status=%s spm=%ld quality=%ld%% faults clip=%lu gap=%lu bad=%lu timeout=%lu\r\n",
           cadence_status_str(cad.status), (long)(cad.spm + 0.5f), (long)(cad.quality * 100.0f),
           (unsigned long)cad.faults[CAD_FAULT_CLIP], (unsigned long)cad.faults[CAD_FAULT_GAP],
           (unsigned long)cad.faults[CAD_FAULT_BAD_SAMPLE], (unsigned long)cad.faults[CAD_FAULT_TIMEOUT]);
}

static void log_faults(void)
{
    uint32_t sum = 0;
    for (int i = 0; i < 5; i++) sum += cad.faults[i];
    if (sum == fault_sum) return;
    fault_sum = sum;
    printf("fault    cadence window invalid (%s)\r\n", cadence_status_str(cad.status));
    control_print_imu();
}

/* Mute, blank the screen, put the IMU to sleep and stop the MCU. Outputs keep their levels in
   STOP mode, so the amplifier stays disabled. Only the power switch brings it back. */
static void power_off(void)
{
    printf("battery  %d mV: shutting down\r\n", (int)pwr.mv);
    splash("BATTERY LOW", "turning off");
    HAL_Delay(2000);
    player_stop();
    HAL_I2S_DMAStop(&hi2s2);
    oled_power(false);
    imu_sleep();
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
    console_flush();

    __disable_irq();
    SysTick->CTRL = 0;
    for (int i = 0; i < 8; i++) NVIC->ICER[i] = 0xFFFFFFFFu;
    for (;;) HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);
}

void app_task(void)
{
    uint32_t now = HAL_GetTick();
    music_task(now);                     /* audio refill comes first */

    if (now - t_imu >= IMU_POLL_MS) {
        t_imu = now;
        imu_poll(&cad, now);
    }
    if (now - t_cad >= CADENCE_MS) {
        t_cad = now;
        player_task();
        cadence_update(&cad, now, imu_stats()->last_ms);
        power_update(&pwr, power_read_mv());
        log_faults();
        if (pwr.shutdown) power_off();
    }
    player_task();

    control_in_t in = { now, cadence_spm(&cad), cadence_valid(&cad), cadence_status_str(cad.status), (int)pwr.mv, pwr.pct };
    control_update(&in);

    btn_event_t ev;
    while (buttons_event(&ev)) {
        control_button(&ev);
        ui_dirty = true;
    }
    char line[64];
    if (console_getline(line, sizeof(line))) {
        control_command(line);
        ui_dirty = true;
    }

    if (ui_dirty || now - t_ui >= UI_MS) {
        t_ui = now;
        ui_dirty = false;
        control_ui(&ui);
        ui_render(oled_fb(), &ui);
        oled_commit();
    }
    player_task();
    oled_task();

    if (now - t_led >= (music_error() || !imu_stats()->ok ? 100u : 500u)) {
        t_led = now;
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    }
}
