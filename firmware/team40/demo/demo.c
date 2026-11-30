/* Follow-mode demo on a PC: the firmware's own music/player/WSOLA code plays a song through the
   laptop speakers, and the arrow keys stand in for the runner's cadence.

   demo                      the sample songs in tools/music_prep/demo/songs
   demo song.wav 128         any 44.1 kHz 16-bit stereo WAV and its BPM
   demo <folder>             a folder made by music_prep prep (INDEX.CSV + TRKnnn.WAV)
   demo --render             no sound card: scripted run written to demo_out.wav */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fatfs.h"
#include "main.h"
#include "music.h"
#include "player.h"

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#endif

#define SR       44100
#define HALF     PLAYER_HALF_FRAMES
#define HALF_MS  (1000.0 * HALF / SR)
#define DEFAULT_SONGS "../../../tools/music_prep/demo/songs"

/* ---- the bits of HAL and FatFs that player.c and music.c use ---- */

GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
FATFS SDFatFS;
char SDPath[4] = "0:/";
I2S_HandleTypeDef hi2s2;
static int16_t *dma;
static uint16_t dma_n;

void HAL_GPIO_WritePin(GPIO_TypeDef *p, uint32_t pin, GPIO_PinState s) { (void)p; (void)pin; (void)s; }
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p, uint32_t pin) { (void)p; (void)pin; return GPIO_PIN_RESET; }
HAL_StatusTypeDef HAL_I2S_Transmit_DMA(I2S_HandleTypeDef *h, uint16_t *buf, uint16_t n)
{
    (void)h;
    dma = (int16_t *)buf;
    dma_n = n;
    return HAL_OK;
}

static char dir[600];
static char index_csv[1400];      /* made up when playing a single song */
static FILE *open_files[8];

FRESULT f_mount(FATFS *fs, const char *path, uint8_t opt) { (void)fs; (void)path; (void)opt; return FR_OK; }

FRESULT f_open(FIL *fp, const char *path, uint8_t mode)
{
    (void)mode;
    fp->pos = 0;
    if (index_csv[0] && !strcmp(path, "INDEX.CSV")) {
        fp->id = -1;
        fp->size = (uint32_t)strlen(index_csv);
        return FR_OK;
    }
    char full[600];
    snprintf(full, sizeof(full), "%s/%s", dir, path);
    for (int i = 0; i < 8; i++)
        if (!open_files[i]) {
            open_files[i] = fopen(full, "rb");
            if (!open_files[i]) return FR_NO_FILE;
            fseek(open_files[i], 0, SEEK_END);
            fp->size = (uint32_t)ftell(open_files[i]);
            fseek(open_files[i], 0, SEEK_SET);
            fp->id = i;
            return FR_OK;
        }
    return FR_DISK_ERR;
}

FRESULT f_read(FIL *fp, void *buf, UINT n, UINT *got)
{
    if (fp->id < 0) {
        UINT k = 0;
        while (k < n && fp->pos < fp->size) ((char *)buf)[k++] = index_csv[fp->pos++];
        *got = k;
        return FR_OK;
    }
    *got = (UINT)fread(buf, 1, n, open_files[fp->id]);
    fp->pos += *got;
    return FR_OK;
}

FRESULT f_lseek(FIL *fp, uint32_t ofs)
{
    fp->pos = ofs;
    if (fp->id >= 0) fseek(open_files[fp->id], (long)ofs, SEEK_SET);
    return FR_OK;
}

FRESULT f_close(FIL *fp)
{
    if (fp->id >= 0 && open_files[fp->id]) {
        fclose(open_files[fp->id]);
        open_files[fp->id] = NULL;
    }
    return FR_OK;
}

FRESULT f_stat(const char *path, FILINFO *fno)
{
    (void)fno;
    if (index_csv[0] && !strcmp(path, "INDEX.CSV")) return FR_OK;
    char full[600];
    snprintf(full, sizeof(full), "%s/%s", dir, path);
    FILE *f = fopen(full, "rb");
    if (!f) return FR_NO_FILE;
    fclose(f);
    return FR_OK;
}

static bool ends_with(const char *s, const char *end)
{
    size_t n = strlen(s), m = strlen(end);
    if (n < m) return false;
    for (size_t i = 0; i < m; i++) {
        char a = s[n - m + i], b = end[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (a != b) return false;
    }
    return true;
}

/* The sample songs, found from the current folder or from where demo.exe lives. */
static const char *default_songs(const char *exe)
{
    static char path[600];
    snprintf(path, sizeof(path), "%s/INDEX.CSV", DEFAULT_SONGS);
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return DEFAULT_SONGS;
    }
    const char *slash = strrchr(exe, '/'), *bslash = strrchr(exe, '\\');
    if (bslash > slash) slash = bslash;
    if (!slash) return DEFAULT_SONGS;
    snprintf(path, sizeof(path), "%.*s/%s", (int)(slash - exe), exe, DEFAULT_SONGS);
    return path;
}

/* ---- one DMA half: the "hardware" frees a half, the firmware main loop refills it ---- */

static double now_ms;
static int half;
static float cadence;

static const int16_t *next_block(void)
{
    if (half == 0) HAL_I2S_TxHalfCpltCallback(&hi2s2);
    else HAL_I2S_TxCpltCallback(&hi2s2);
    now_ms += HALF_MS;
    music_set_cadence(cadence, true);
    music_task((uint32_t)now_ms);
    const int16_t *p = half == 0 ? dma : dma + dma_n / 2;
    half ^= 1;
    return p;
}

static void status(void)
{
    const track_match_t *m = music_current();
    const char *name = m ? (m->track->title[0] ? m->track->title : m->track->file) : "-";
    float tempo = music_tempo();
    track_match_t fit;
    bool reachable = false;
    for (int i = 0; i < music_index()->count; i++)
        reachable |= track_fit(&music_index()->tracks[i], cadence, &fit);
    if (m && music_state() != MUSIC_STOPPED)
        printf("\r  cadence %5.1f spm  |  %-19.19s %5.1f BPM  stretch x%.3f  ->  music %5.1f BPM  (off by %+.1f)  %s",
               cadence, name, m->track->bpm * m->multiplier, m->ratio, tempo, tempo - cadence,
               reachable ? "              " : "no song can stretch that far");
    else
        printf("\r  cadence %5.1f spm  |  %-60s", cadence, music_state() == MUSIC_PAUSED ? "paused" : "stopped");
    fflush(stdout);
}

static bool load(int argc, char **argv, float *start)
{
    const char *song = default_songs(argv[0]);
    float bpm = 0.0f;
    int a = 1;
    while (a < argc && (!strcmp(argv[a], "--render") || ends_with(argv[a], ".exe"))) a++;
    if (a < argc) {
        song = argv[a];
        bpm = a + 1 < argc ? (float)atof(argv[a + 1]) : 0.0f;
    }

    const char *ext = strrchr(song, '.');
    if (ext && (!strcmp(ext, ".wav") || !strcmp(ext, ".WAV"))) {
        if (bpm <= 0.0f) {
            printf("give the song's BPM too: demo song.wav 128\n");
            return false;
        }
        const char *slash = strrchr(song, '/'), *bslash = strrchr(song, '\\');
        if (bslash > slash) slash = bslash;
        const char *file = slash ? slash + 1 : song;
        snprintf(dir, sizeof(dir), "%.*s", slash ? (int)(slash - song) : 1, slash ? song : ".");
        char title[64];
        snprintf(title, sizeof(title), "%.*s", (int)(strrchr(file, '.') - file), file);
        for (char *c = title; *c; c++) {
            if (*c == '_') *c = ' ';
            if (c == title || c[-1] == ' ') *c = (char)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
        }
        snprintf(index_csv, sizeof(index_csv), "file,bpm,confidence,first_beat_s,duration_s,title\n%s,%.2f,1,0,0,%s\n",
                 file, bpm, title);
    } else {
        snprintf(dir, sizeof(dir), "%s", song);
    }

    if (!music_init()) {
        printf("can't load music from %s: %s\n", song, music_error() ? music_error() : "?");
        return false;
    }
    const track_index_t *idx = music_index();
    const track_t *t = &idx->tracks[0];
    float lo = 1e9f, hi = 0.0f;
    for (int i = 0; i < idx->count; i++) {
        float b = idx->tracks[i].bpm >= 100.0f ? idx->tracks[i].bpm : 2.0f * idx->tracks[i].bpm;
        if (b < lo) lo = b;
        if (b > hi) hi = b;
    }
    *start = idx->count > 1 ? 160.0f : lo;
    music_set_volume(15);
    music_set_mode(MODE_FOLLOW);
    music_set_cadence(*start, true);
    music_play_pause();
    if (music_state() != MUSIC_PLAYING) {
        printf("can't play %s (needs 44.1 kHz 16-bit stereo WAV)\n", t->file);
        return false;
    }
    printf("%d song(s), %.0f-%.0f BPM. Each can stretch 10%%, so together they follow %.0f-%.0f spm.\n", idx->count, lo,
           hi, 0.9f * lo, 1.1f * hi);
    printf("The music moves toward a new cadence at up to %.0f BPM per second, like on the device.\n", MUSIC_SLEW_SPM_S);
    return true;
}

/* Scripted run without a sound card: steady, speed up, slow down, written to demo_out.wav. */
static int render(void)
{
    const struct { float t, spm; } plan[] = { { 0, 0 }, { 8, 6 }, { 16, 12 }, { 24, -6 }, { 32, -12 }, { 40, 0 } };
    float base = cadence;
    FILE *f = fopen("demo_out.wav", "wb");
    if (!f) return 1;
    fseek(f, 44, SEEK_SET);
    uint32_t frames = 0;
    for (int p = 0; p < 5; p++) {
        cadence = base + plan[p].spm;
        printf("\n%2.0f s: runner at %.0f spm\n", plan[p].t, cadence);
        for (double t = plan[p].t; t < plan[p + 1].t; t += HALF_MS / 1000.0) {
            const int16_t *b = next_block();
            fwrite(b, 4, HALF, f);
            frames += HALF;
            if ((int)(t * 1000) % 1000 < (int)HALF_MS) status();
        }
    }
    uint8_t h[44] = "RIFF....WAVEfmt ";
    uint32_t v[] = { 36 + frames * 4, 16, 0x00020001, SR, SR * 4, 0x00100004 };
    memcpy(h + 4, &v[0], 4);
    memcpy(h + 16, &v[1], 16);
    memcpy(h + 32, &v[5], 4);
    memcpy(h + 36, "data", 4);
    uint32_t data = frames * 4;
    memcpy(h + 40, &data, 4);
    fseek(f, 0, SEEK_SET);
    fwrite(h, 1, 44, f);
    fclose(f);
    printf("\nwrote demo_out.wav\n");
    return 0;
}

#ifdef _WIN32
#define NBUF 4

static int live(void)
{
    WAVEFORMATEX fmt = { WAVE_FORMAT_PCM, 2, SR, SR * 4, 4, 16, 0 };
    HWAVEOUT wo;
    if (waveOutOpen(&wo, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        printf("no audio output, try: demo --render\n");
        return 1;
    }
    static int16_t buf[NBUF][HALF * 2];
    WAVEHDR hdr[NBUF];
    for (int i = 0; i < NBUF; i++) {
        memset(&hdr[i], 0, sizeof(hdr[i]));
        hdr[i].lpData = (LPSTR)buf[i];
        hdr[i].dwBufferLength = sizeof(buf[i]);
        waveOutPrepareHeader(wo, &hdr[i], sizeof(hdr[i]));
        memcpy(buf[i], next_block(), sizeof(buf[i]));
        waveOutWrite(wo, &hdr[i], sizeof(hdr[i]));
    }

    printf("\n  UP/DOWN: cadence +-1   RIGHT/LEFT: +-5   N: next song   SPACE: pause   Q: quit\n\n");
    DWORD last = 0;
    for (;;) {
        for (int i = 0; i < NBUF; i++)
            if (hdr[i].dwFlags & WHDR_DONE) {
                memcpy(buf[i], next_block(), sizeof(buf[i]));
                waveOutWrite(wo, &hdr[i], sizeof(hdr[i]));
            }
        while (_kbhit()) {
            int c = _getch();
            if (c == 0 || c == 224) {
                c = _getch();
                if (c == 72) cadence += 1;
                if (c == 80) cadence -= 1;
                if (c == 77) cadence += 5;
                if (c == 75) cadence -= 5;
            } else if (c == ' ') {
                music_play_pause();
            } else if (c == 'n' || c == 'N') {
                music_next();
            } else if (c == 'q' || c == 'Q' || c == 27) {
                waveOutReset(wo);
                waveOutClose(wo);
                printf("\n");
                return 0;
            }
            if (cadence < 60) cadence = 60;
            if (cadence > 240) cadence = 240;
        }
        if (GetTickCount() - last >= 100) {
            last = GetTickCount();
            status();
        }
        Sleep(2);
    }
}
#endif

int main(int argc, char **argv)
{
    bool render_only = argc > 1 && !strcmp(argv[1], "--render");
    if (!load(argc, argv, &cadence)) return 1;
#ifdef _WIN32
    if (!render_only) return live();
#else
    (void)render_only;
#endif
    return render();
}
