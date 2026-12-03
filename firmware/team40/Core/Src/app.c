#include "app.h"

#include <math.h>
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
static bool ui_dirty, debug_screen;

static void splash(const char *l1, const char *l2)
{
    gfx_t *g = oled_fb();
    gfx_clear(g);
    gfx_text(g, (128 - gfx_text_width(l1)) / 2, 20, l1);
    gfx_text(g, (128 - gfx_text_width(l2)) / 2, 34, l2);
    oled_commit();
    while (oled_ok() && oled_busy()) oled_task();
}

/* Hold UP + DOWN for 1 s to switch between the normal screen and this one. */
static void render_debug(uint32_t now)
{
    gfx_t *g = oled_fb();
    const imu_stats_t *im = imu_stats();
    const track_match_t *m = music_current();
    const player_load_t *ld = player_load();
    char s[32];
    long tempo10 = (long)(music_tempo() * 10.0f + 0.5f);
    unsigned rate10 = (unsigned)(im->rate_hz * 10.0f + 0.5f);
    unsigned fill100 = (unsigned)(ld->max_cycles / 840u);

    gfx_clear(g);
    snprintf(s, sizeof(s), "DEBUG       t %lus", (unsigned long)(now / 1000));
    gfx_text(g, 0, 0, s);
    if (cadence_valid(&cad)) snprintf(s, sizeof(s), "cad %ld q%d%%", (long)(cad.spm + 0.5f), (int)(cad.quality * 100.0f));
    else snprintf(s, sizeof(s), "cad -- %s", cadence_status_str(cad.status));
    gfx_text(g, 0, 8, s);
    snprintf(s, sizeof(s), "imu %s %u.%uHz %luk", im->ok ? "ok" : "ERR", rate10 / 10, rate10 % 10,
             (unsigned long)(im->samples / 1000));
    gfx_text(g, 0, 16, s);
    snprintf(s, sizeof(s), "flt c%lu g%lu b%lu t%lu e%lu", (unsigned long)cad.faults[CAD_FAULT_CLIP],
             (unsigned long)cad.faults[CAD_FAULT_GAP], (unsigned long)cad.faults[CAD_FAULT_BAD_SAMPLE],
             (unsigned long)cad.faults[CAD_FAULT_TIMEOUT], (unsigned long)im->comm_errors);
    gfx_text(g, 0, 24, s);
    if (m) snprintf(s, sizeof(s), "%s %d.%03d", m->track->file, (int)m->ratio, (int)(m->ratio * 1000 + 0.5f) % 1000);
    else snprintf(s, sizeof(s), "%s", music_error() ? music_error() : "no track");
    gfx_text(g, 0, 32, s);
    snprintf(s, sizeof(s), "bpm %ld.%ld lpf %d", tempo10 / 10, tempo10 % 10, (int)fx_cutoff(player_fx()));
    gfx_text(g, 0, 40, s);
    snprintf(s, sizeof(s), "und %lu fill %u.%02ums", (unsigned long)player_underruns(), fill100 / 100, fill100 % 100);
    gfx_text(g, 0, 48, s);
    float ax = im->raw[0] / 2.048f, ay = im->raw[1] / 2.048f, az = im->raw[2] / 2.048f;
    snprintf(s, sizeof(s), "bat %dmV |a| %dmg", (int)pwr.mv, (int)sqrtf(ax * ax + ay * ay + az * az));
    gfx_text(g, 0, 56, s);
}

static void debug_toggle(uint32_t now)
{
    static uint32_t held_since;
    static bool latched;
    uint8_t mask = (1u << BTN_UP) | (1u << BTN_DOWN);
    if ((buttons_raw() & mask) != mask) {
        held_since = 0;
        latched = false;
        return;
    }
    if (!held_since) held_since = now;
    if (!latched && now - held_since >= 1000) {
        latched = true;
        debug_screen = !debug_screen;
        ui_dirty = true;
    }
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
#if FW_MODE != 3
    control_follow_only(FW_MODE == 2);
#endif
    buttons_start();

    printf("oled     %s\r\n", yes(oled));
    printf("imu      %s\r\n", yes(imu));
    if (lib) printf("library  ok, %d tracks\r\n", music_index()->count);
    else printf("library  FAIL: %s\r\n", music_error());
    printf("battery  %d mV, %d%%\r\n", mv, pwr.pct);
#if FW_MODE == 2
    printf("Follow mode, LEFT/RIGHT set the cadence. Type help for UART commands.\r\n");
#elif FW_MODE == 0
    printf("Follow mode, cadence from the IMU. Type help for UART commands.\r\n");
#else
    printf("PLAY starts music. Type help for UART commands.\r\n");
#endif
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

    debug_toggle(now);
    if (ui_dirty || now - t_ui >= UI_MS) {
        t_ui = now;
        ui_dirty = false;
        if (debug_screen) {
            render_debug(now);
        } else {
            control_ui(&ui);
            ui_render(oled_fb(), &ui);
        }
        oled_commit();
    }
    player_task();
    oled_task();

    if (now - t_led >= (music_error() || (FW_MODE != 2 && !imu_stats()->ok) ? 100u : 500u)) {
        t_led = now;
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    }
}
