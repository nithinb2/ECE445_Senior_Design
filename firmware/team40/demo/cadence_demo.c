/* Runs recorded phone accelerometer data through the firmware's cadence detector (Core/Src/cadence.c,
   the same code that runs on the board) and compares it with an independent spectral estimate.

   Input: a Sensor Logger recording (AccelerometerUncalibrated.csv with time,seconds_elapsed,z,y,x in g),
   or any CSV with seconds_elapsed (or time in s) and x,y,z columns in g or m/s^2.

   The samples are resampled to the IMU's 200 Hz and rounded to the ICM-42688's +-16 g / 2048 LSB scale,
   so the detector sees what it would see on the board. Writes cadence_out.csv for plotting.

   cadence_demo <recording> --bin IMU.BIN also writes those 200 Hz samples (int16 x,y,z little-endian)
   for FW_MODE 4, which replays IMU.BIN from the SD card through the detector on the board. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cadence.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEFAULT_CSV "../../../tools/imu_data/phone_run/AccelerometerUncalibrated.csv"
#define FS          200.0
#define REF_WIN_S   8.0
#define LSB_PER_G   2048.0

typedef struct { double t, x, y, z; } row_t;
typedef struct { float t, spm, ref; } upd_t;

static int cmp_float(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static float median(float *v, int n)
{
    qsort(v, (size_t)n, sizeof(float), cmp_float);
    return n ? (n % 2 ? v[n / 2] : 0.5f * (v[n / 2 - 1] + v[n / 2])) : 0.0f;
}

static row_t *rows;
static size_t n_rows;

static int col_index(char *header, const char *name)
{
    int i = 0;
    for (char *tok = strtok(header, ",\r\n"); tok; tok = strtok(NULL, ",\r\n"), i++)
        if (!strcmp(tok, name)) return i;
    return -1;
}

static int load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[512], h[512];
    if (!fgets(line, sizeof(line), f)) { fclose(f); return 0; }
    int ct, cx, cy, cz;
    strcpy(h, line); ct = col_index(h, "seconds_elapsed");
    if (ct < 0) { strcpy(h, line); ct = col_index(h, "time"); }
    strcpy(h, line); cx = col_index(h, "x");
    strcpy(h, line); cy = col_index(h, "y");
    strcpy(h, line); cz = col_index(h, "z");
    if (ct < 0 || cx < 0 || cy < 0 || cz < 0) {
        fprintf(stderr, "need columns seconds_elapsed (or time), x, y, z\n");
        fclose(f);
        return 0;
    }
    size_t cap = 4096;
    rows = malloc(cap * sizeof(row_t));
    while (fgets(line, sizeof(line), f)) {
        double v[16] = { 0 };
        int i = 0;
        for (char *tok = strtok(line, ",\r\n"); tok && i < 16; tok = strtok(NULL, ",\r\n")) v[i++] = atof(tok);
        if (n_rows == cap) rows = realloc(rows, (cap *= 2) * sizeof(row_t));
        rows[n_rows++] = (row_t){ v[ct], v[cx], v[cy], v[cz] };
    }
    fclose(f);
    return n_rows > 100;
}

/* Independent check: strongest step rate in |a| over the last REF_WIN_S, by a windowed DFT scan of
   60-220 /min in 0.25 steps (tables built once). */
#define REF_MIN  60.0
#define REF_STEP 0.25
#define REF_N    641

static double reference_spm(const float *mag, int n)
{
    static double *cs, *sn;
    if (!cs) {
        cs = malloc((size_t)REF_N * n * sizeof(double));
        sn = malloc((size_t)REF_N * n * sizeof(double));
        for (int k = 0; k < REF_N; k++) {
            double w = 2 * M_PI * (REF_MIN + k * REF_STEP) / 60.0 / FS;
            for (int i = 0; i < n; i++) {
                double hann = 0.5 - 0.5 * cos(2 * M_PI * i / (n - 1));
                cs[(size_t)k * n + i] = hann * cos(w * i);
                sn[(size_t)k * n + i] = hann * sin(w * i);
            }
        }
    }
    double mean = 0, best = -1;
    int best_k = 0;
    for (int i = 0; i < n; i++) mean += mag[i];
    mean /= n;
    for (int k = 0; k < REF_N; k++) {
        const double *c = cs + (size_t)k * n, *s = sn + (size_t)k * n;
        double re = 0, im = 0;
        for (int i = 0; i < n; i++) {
            re += (mag[i] - mean) * c[i];
            im += (mag[i] - mean) * s[i];
        }
        if (re * re + im * im > best) { best = re * re + im * im; best_k = k; }
    }
    return REF_MIN + best_k * REF_STEP;
}

int main(int argc, char **argv)
{
    char path[1024];
    const char *src = DEFAULT_CSV, *bin_path = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bin") && i + 1 < argc) bin_path = argv[++i];
        else src = argv[i];
    }
    snprintf(path, sizeof(path), "%s", src);
    size_t len = strlen(path);
    if (len < 4 || strcmp(path + len - 4, ".csv"))     /* a folder: use the raw (with gravity) file */
        snprintf(path + len, sizeof(path) - len, "/AccelerometerUncalibrated.csv");
    if (!load(path)) {
        fprintf(stderr, "can't read %s\nusage: cadence_demo [recording folder or .csv]\n", path);
        return 1;
    }

    /* Units and gravity check. */
    double mean_mag = 0;
    for (size_t i = 0; i < n_rows; i++)
        mean_mag += sqrt(rows[i].x * rows[i].x + rows[i].y * rows[i].y + rows[i].z * rows[i].z);
    mean_mag /= n_rows;
    double scale = mean_mag > 5.0 ? 1.0 / 9.80665 : 1.0;          /* m/s^2 -> g */
    if (mean_mag * scale < 0.5)
        printf("warning: |a| averages %.2f g, this looks like gravity-removed data; use AccelerometerUncalibrated.csv\n",
               mean_mag * scale);

    double t0 = rows[0].t, t1 = rows[n_rows - 1].t;
    printf("%s\n%zu samples, %.1f s, %.1f Hz from the phone -> resampled to %.0f Hz\n\n", path, n_rows, t1 - t0,
           (n_rows - 1) / (t1 - t0), FS);

    static cadence_t cad;
    cadence_init(&cad, (float)FS);
    FILE *out = fopen("cadence_out.csv", "w");
    if (out) fprintf(out, "t_s,status,cadence_spm,quality,reference_spm\n");
    FILE *bin = bin_path ? fopen(bin_path, "wb") : NULL;
    if (bin_path && !bin) fprintf(stderr, "can't write %s\n", bin_path);

    int ref_n = (int)(REF_WIN_S * FS);
    int max_upd = (int)((t1 - t0) * 4.0) + 8, n_upd = 0;
    upd_t *upd = calloc((size_t)max_upd, sizeof(upd_t));
    float *mag = calloc((size_t)ref_n, sizeof(float));
    int filled = 0, valid = 0, updates = 0, within1 = 0, within2 = 0, compared = 0;
    double abs_err = 0, next_update = 0.25, next_print = 1.0;
    size_t j = 0;

    printf("   t   status    cadence  quality  reference  error\n");
    for (long k = 0;; k++) {
        double t = t0 + k / FS;
        if (t > t1) break;
        while (j + 1 < n_rows - 1 && rows[j + 1].t < t) j++;
        const row_t *a = &rows[j], *b = &rows[j + 1];
        double u = b->t > a->t ? (t - a->t) / (b->t - a->t) : 0;
        double g[3] = { (a->x + u * (b->x - a->x)) * scale, (a->y + u * (b->y - a->y)) * scale,
                        (a->z + u * (b->z - a->z)) * scale };

        /* Same path as the board: int16 at 2048 LSB/g, a full-scale sample counts as clipped. */
        bool clip = false;
        for (int i = 0; i < 3; i++) {
            double c = round(g[i] * LSB_PER_G);
            if (c >= 32767 || c <= -32767) { clip = true; c = c > 0 ? 32767 : -32767; }
            g[i] = c / LSB_PER_G;
        }
        if (clip) cadence_fault(&cad, CAD_FAULT_CLIP);
        if (bin) {
            uint8_t le[6];
            for (int i = 0; i < 3; i++) {
                int16_t c = (int16_t)lround(g[i] * LSB_PER_G);
                le[2 * i] = (uint8_t)(c & 0xFF);
                le[2 * i + 1] = (uint8_t)((uint16_t)c >> 8);
            }
            fwrite(le, 1, 6, bin);
        }
        cadence_push(&cad, (float)g[0], (float)g[1], (float)g[2]);

        memmove(mag, mag + 1, (size_t)(ref_n - 1) * sizeof(float));
        mag[ref_n - 1] = (float)sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
        filled++;

        double now = t - t0;
        if (now >= next_update) {
            next_update += 0.25;
            uint32_t ms = (uint32_t)(now * 1000.0);
            cadence_update(&cad, ms, ms);
            updates++;
            bool ok = cadence_valid(&cad);
            valid += ok;
            double ref = filled >= ref_n ? reference_spm(mag, ref_n) : 0;
            double err = ok && ref > 0 ? cadence_spm(&cad) - ref : 0;
            if (ok && ref > 0) {
                compared++;
                abs_err += fabs(err);
                within1 += fabs(err) <= 1.0;
                within2 += fabs(err) <= 2.0;
            }
            if (n_upd < max_upd)
                upd[n_upd++] = (upd_t){ (float)now, ok ? cadence_spm(&cad) : 0.0f, (float)ref };
            if (out)
                fprintf(out, "%.2f,%s,%.2f,%.3f,%.2f\n", now, cadence_status_str(cad.status),
                        ok ? cadence_spm(&cad) : 0.0, cad.quality, ref);
            if (now >= next_print) {
                next_print += 5.0;
                if (ok) printf("%5.1f  %-8s  %6.1f    %4.2f     %6.1f   %+5.1f\n", now, cadence_status_str(cad.status),
                               cadence_spm(&cad), cad.quality, ref, ref > 0 ? err : 0);
                else printf("%5.1f  %-8s     --                %6.1f\n", now, cadence_status_str(cad.status), ref);
            }
        }
    }
    if (out) fclose(out);
    if (bin) {
        printf("wrote %s (%ld bytes, %.1f s at 200 Hz) for FW_MODE 4\n", bin_path, ftell(bin), ftell(bin) / 6.0 / FS);
        fclose(bin);
    }

    printf("\nvalid cadence on %d of %d updates (%.0f%%)\n", valid, updates, 100.0 * valid / updates);
    if (compared)
        printf("vs reference: mean |error| %.2f spm, within 1 spm %.0f%%, within 2 spm %.0f%%\n", abs_err / compared,
               100.0 * within1 / compared, 100.0 * within2 / compared);

    /* Medians per 10 s block: easier to read than the raw timeline. */
    printf("\n block     firmware  reference\n");
    float *a = malloc((size_t)n_upd * sizeof(float)), *b = malloc((size_t)n_upd * sizeof(float));
    for (double s0 = 0; s0 < t1 - t0; s0 += 10.0) {
        int na = 0, nb = 0;
        for (int i = 0; i < n_upd; i++) {
            if (upd[i].t < s0 || upd[i].t >= s0 + 10.0) continue;
            if (upd[i].spm > 0) a[na++] = upd[i].spm;
            if (upd[i].ref > 0) b[nb++] = upd[i].ref;
        }
        printf("%3.0f-%-4.0f  %7.1f    %7.1f\n", s0, s0 + 10, na ? median(a, na) : 0.0f, nb ? median(b, nb) : 0.0f);
    }
    free(a);
    free(b);
    free(upd);
    printf("wrote cadence_out.csv\n");
    free(mag);
    free(rows);
    return 0;
}
