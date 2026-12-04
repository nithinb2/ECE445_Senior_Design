/* Host stand-in for FatFs: files are served by the simulation (sim_sd.c). */
#ifndef FATFS_H
#define FATFS_H

#include <stdint.h>

typedef unsigned int UINT;
typedef enum { FR_OK = 0, FR_DISK_ERR, FR_NO_FILE = 4, FR_NOT_READY = 3 } FRESULT;
typedef struct { int id; uint32_t pos; uint32_t size; } FIL;
typedef struct { int dummy; } FATFS;
typedef struct { uint32_t fsize; } FILINFO;

#define FA_READ 0x01

extern FATFS SDFatFS;
extern char SDPath[4];

FRESULT f_mount(FATFS *fs, const char *path, uint8_t opt);
FRESULT f_open(FIL *fp, const char *path, uint8_t mode);
FRESULT f_read(FIL *fp, void *buf, UINT btr, UINT *br);
FRESULT f_lseek(FIL *fp, uint32_t ofs);
FRESULT f_close(FIL *fp);
FRESULT f_stat(const char *path, FILINFO *fno);
#define f_size(fp) ((fp)->size)

#endif
