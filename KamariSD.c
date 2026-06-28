/**
 * @file    KamariSD.c
 * @brief   Implementasi library KamariSD
 * @author  KamariTech
 * @version 1.0.0
 */

#include "KamariSD.h"
#include <string.h>

/* ----------------------------------------------------------
 * PRIVATE: CS PIN CONTROL
 * CS aktif LOW → pull LOW untuk mulai komunikasi
 * ---------------------------------------------------------- */
static inline void CS_Select(KamariSD_t *sd) {
    HAL_GPIO_WritePin(sd->cs_port, sd->cs_pin, GPIO_PIN_RESET);
}

static inline void CS_Deselect(KamariSD_t *sd) {
    HAL_GPIO_WritePin(sd->cs_port, sd->cs_pin, GPIO_PIN_SET);
}

/* ----------------------------------------------------------
 * PRIVATE: SPI SPEED SWITCH
 * Manipulasi register CR1 untuk ganti prescaler on-the-fly
 * tanpa perlu reinit SPI peripheral
 *
 * Bit [5:3] di SPI_CR1 adalah BR (Baud Rate control):
 *   000 → /2
 *   001 → /4
 *   ...
 *   111 → /256
 * ---------------------------------------------------------- */
static void SD_SetSpeed(KamariSD_t *sd, uint32_t prescaler) {
    /* Pastikan SPI tidak sedang busy */
    while (sd->hspi->Instance->SR & SPI_SR_BSY);

    /* Clear bit BR [5:3] lalu set prescaler baru */
    CLEAR_BIT(sd->hspi->Instance->CR1, SPI_CR1_BR);
    SET_BIT(sd->hspi->Instance->CR1, prescaler);
}

/* ----------------------------------------------------------
 * PRIVATE: MUTEX HELPER
 * Hanya aktif jika KAMARI_SD_USE_RTOS di-define
 * ---------------------------------------------------------- */
#ifdef KAMARI_SD_USE_RTOS

static inline bool SD_MutexTake(KamariSD_t *sd) {
    return (osMutexAcquire(sd->mutex, KAMARI_SD_TIMEOUT_MS) == osOK);
}

static inline void SD_MutexGive(KamariSD_t *sd) {
    osMutexRelease(sd->mutex);
}

#else
/* Bare-metal: mutex tidak ada, langsung lewat */
static inline bool SD_MutexTake(KamariSD_t *sd) { (void)sd; return true; }
static inline void SD_MutexGive(KamariSD_t *sd) { (void)sd; }
#endif

/* ----------------------------------------------------------
 * PRIVATE: MOUNT HELPER
 * ---------------------------------------------------------- */
static KamariSD_Status_t SD_Mount(KamariSD_t *sd) {
    FRESULT res = f_mount(&sd->fs, "", 1);
    if (res != FR_OK) return KAMARI_SD_ERR_MOUNT;
    sd->mounted = true;
    return KAMARI_SD_OK;
}

/* ==========================================================
 * PUBLIC API IMPLEMENTATION
 * ========================================================== */

/**
 * @brief Init SD Card
 * Urutan:
 * 1. Simpan handle SPI & CS pin ke instance
 * 2. Buat mutex (jika RTOS)
 * 3. Set CS HIGH (idle)
 * 4. Set SPI ke kecepatan INIT (lambat, < 400 KHz)
 * 5. Mount filesystem FatFs
 * 6. Switch SPI ke kecepatan DATA (cepat)
 */
KamariSD_Status_t KamariSD_Init(KamariSD_t *sd,
                                 SPI_HandleTypeDef *hspi,
                                 GPIO_TypeDef *cs_port,
                                 uint16_t cs_pin)
{
    /* Simpan konfigurasi ke instance */
    sd->hspi     = hspi;
    sd->cs_port  = cs_port;
    sd->cs_pin   = cs_pin;
    sd->mounted  = false;

#ifdef KAMARI_SD_USE_RTOS
    /* Buat mutex untuk proteksi thread-safe */
    sd->mutex = osMutexNew(NULL);
    if (sd->mutex == NULL) return KAMARI_SD_ERR_MUTEX;
#endif

    /* CS idle HIGH */
    CS_Deselect(sd);

    /* Set SPI lambat untuk init SD Card (wajib < 400 KHz) */
    SD_SetSpeed(sd, KAMARI_SD_SPI_INIT_PRESCALER);

    /* Delay singkat agar SD Card siap */
    HAL_Delay(10);

    /* Mount filesystem */
    KamariSD_Status_t status = SD_Mount(sd);
    if (status != KAMARI_SD_OK) return status;

    /* Mount berhasil → switch ke kecepatan tinggi */
    SD_SetSpeed(sd, KAMARI_SD_SPI_DATA_PRESCALER);

    return KAMARI_SD_OK;
}

/**
 * @brief DeInit — unmount filesystem & hapus mutex
 */
KamariSD_Status_t KamariSD_DeInit(KamariSD_t *sd) {
    if (!sd->mounted) return KAMARI_SD_OK;

    f_mount(NULL, "", 0);
    sd->mounted = false;

#ifdef KAMARI_SD_USE_RTOS
    osMutexDelete(sd->mutex);
#endif

    return KAMARI_SD_OK;
}

/**
 * @brief Tulis file (overwrite)
 * Mode FA_WRITE | FA_CREATE_ALWAYS → selalu buat baru / timpa
 */
KamariSD_Status_t KamariSD_WriteFile(KamariSD_t *sd,
                                      const char *path,
                                      const char *data)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    FIL     file;
    UINT    bw;
    FRESULT res;
    KamariSD_Status_t status = KAMARI_SD_OK;

    res = f_open(&file, path, FA_WRITE | FA_CREATE_ALWAYS);
    if (res != FR_OK) { status = KAMARI_SD_ERR_OPEN; goto done; }

    res = f_write(&file, data, strlen(data), &bw);
    if (res != FR_OK || bw == 0) status = KAMARI_SD_ERR_WRITE;

    f_close(&file);

done:
    SD_MutexGive(sd);
    return status;
}

/**
 * @brief Append data ke akhir file
 * Mode FA_WRITE | FA_OPEN_APPEND → buka & pindah ke EOF
 */
KamariSD_Status_t KamariSD_AppendFile(KamariSD_t *sd,
                                       const char *path,
                                       const char *data)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    FIL     file;
    UINT    bw;
    FRESULT res;
    KamariSD_Status_t status = KAMARI_SD_OK;

    res = f_open(&file, path, FA_WRITE | FA_OPEN_APPEND);
    if (res != FR_OK) { status = KAMARI_SD_ERR_OPEN; goto done; }

    res = f_write(&file, data, strlen(data), &bw);
    if (res != FR_OK || bw == 0) status = KAMARI_SD_ERR_WRITE;

    f_close(&file);

done:
    SD_MutexGive(sd);
    return status;
}

/**
 * @brief Baca file ke buffer
 * Baca maksimal (buf_size - 1) bytes, lalu null-terminate
 */
KamariSD_Status_t KamariSD_ReadFile(KamariSD_t *sd,
                                     const char *path,
                                     char *buf,
                                     uint32_t buf_size)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!buf || buf_size == 0) return KAMARI_SD_ERR_PATH;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    FIL     file;
    UINT    br;
    FRESULT res;
    KamariSD_Status_t status = KAMARI_SD_OK;

    res = f_open(&file, path, FA_READ);
    if (res != FR_OK) { status = KAMARI_SD_ERR_OPEN; goto done; }

    /* Baca maksimal buf_size-1 agar ada ruang null terminator */
    res = f_read(&file, buf, buf_size - 1, &br);
    if (res != FR_OK) {
        status = KAMARI_SD_ERR_READ;
    } else {
        buf[br] = '\0';  /* Null terminate */
    }

    f_close(&file);

done:
    SD_MutexGive(sd);
    return status;
}

/**
 * @brief Hapus file
 */
KamariSD_Status_t KamariSD_DeleteFile(KamariSD_t *sd,
                                       const char *path)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    KamariSD_Status_t status = KAMARI_SD_OK;

    FRESULT res = f_unlink(path);
    if (res != FR_OK) status = KAMARI_SD_ERR_PATH;

    SD_MutexGive(sd);
    return status;
}

/**
 * @brief Buat directory baru
 */
KamariSD_Status_t KamariSD_MakeDir(KamariSD_t *sd,
                                    const char *path)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    KamariSD_Status_t status = KAMARI_SD_OK;

    FRESULT res = f_mkdir(path);
    /* FR_EXIST dianggap OK (folder sudah ada) */
    if (res != FR_OK && res != FR_EXIST) status = KAMARI_SD_ERR_DIR;

    SD_MutexGive(sd);
    return status;
}

/**
 * @brief List isi directory
 * Mengisi array entries dengan nama file/folder beserta info
 */
KamariSD_Status_t KamariSD_ListDir(KamariSD_t *sd,
                                    const char *path,
                                    KamariSD_DirEntry_t *entries,
                                    uint16_t max_entries,
                                    uint16_t *count)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    DIR      dir;
    FILINFO  fno;
    FRESULT  res;
    KamariSD_Status_t status = KAMARI_SD_OK;
    *count = 0;

    res = f_opendir(&dir, path);
    if (res != FR_OK) { status = KAMARI_SD_ERR_PATH; goto done; }

    while (*count < max_entries) {
        res = f_readdir(&dir, &fno);
        /* fno.fname[0] == 0 → akhir directory */
        if (res != FR_OK || fno.fname[0] == 0) break;

        /* Isi entry */
        strncpy(entries[*count].name, fno.fname, 255);
        entries[*count].name[255] = '\0';
        entries[*count].is_dir    = (fno.fattrib & AM_DIR) ? true : false;
        entries[*count].size      = fno.fsize;
        (*count)++;
    }

    f_closedir(&dir);

done:
    SD_MutexGive(sd);
    return status;
}

/**
 * @brief Ambil info SD Card (total, free, label)
 */
KamariSD_Status_t KamariSD_GetInfo(KamariSD_t *sd,
                                    KamariSD_Info_t *info)
{
    if (!sd->mounted) return KAMARI_SD_ERR_NOT_READY;
    if (!SD_MutexTake(sd)) return KAMARI_SD_ERR_MUTEX;

    DWORD   free_clusters;
    FATFS  *fs_ptr = &sd->fs;
    KamariSD_Status_t status = KAMARI_SD_OK;

    FRESULT res = f_getfree("", &free_clusters, &fs_ptr);
    if (res != FR_OK) { status = KAMARI_SD_ERR_MOUNT; goto done; }

    /* Kalkulasi total & free bytes */
    uint32_t total_clusters = (fs_ptr->n_fatent - 2);
    uint32_t sector_size    = 512;  /* FAT32 standar 512 bytes/sector */

    info->total_bytes = (uint64_t)total_clusters * fs_ptr->csize * sector_size;
    info->free_bytes  = (uint64_t)free_clusters  * fs_ptr->csize * sector_size;

    /* Ambil volume label */
    f_getlabel("", info->label, NULL);

done:
    SD_MutexGive(sd);
    return status;
}

/**
 * @brief Cek apakah SD Card siap
 */
bool KamariSD_IsReady(KamariSD_t *sd) {
    return (sd != NULL && sd->mounted);
}

/**
 * @brief Konversi status ke string untuk debug
 */
const char* KamariSD_StatusStr(KamariSD_Status_t status) {
    switch (status) {
        case KAMARI_SD_OK:            return "OK";
        case KAMARI_SD_ERR_MOUNT:     return "ERR: Mount gagal";
        case KAMARI_SD_ERR_OPEN:      return "ERR: Buka file gagal";
        case KAMARI_SD_ERR_READ:      return "ERR: Baca file gagal";
        case KAMARI_SD_ERR_WRITE:     return "ERR: Tulis file gagal";
        case KAMARI_SD_ERR_NOT_READY: return "ERR: SD Card belum siap";
        case KAMARI_SD_ERR_PATH:      return "ERR: Path tidak valid";
        case KAMARI_SD_ERR_MUTEX:     return "ERR: Mutex gagal";
        case KAMARI_SD_ERR_DIR:       return "ERR: Operasi directory gagal";
        default:                       return "ERR: Unknown";
    }
}
