/**
 * @file    KamariSD.h
 * @brief   Library SD Card via SPI untuk STM32F446RE
 * @author  KamariTech
 * @version 1.0.0
 *
 * ============================================================
 *  WIRING (SPI2):
 *
 *  SD Card Module    STM32F446RE
 *  ─────────────     ───────────
 *  VCC       →       3.3V
 *  GND       →       GND
 *  MOSI      →       PC1  (SPI2_MOSI, AF5)
 *  MISO      →       PC2  (SPI2_MISO, AF5)
 *  SCK       →       PB10 (SPI2_SCK,  AF5)
 *  CS        →       PB12 (GPIO Output)
 *
 * ============================================================
 *  CONTOH PENGGUNAAN (bare-metal):
 *
 *  KamariSD_t sd;
 *  KamariSD_Init(&sd, &hspi2, GPIOB, GPIO_PIN_12);
 *
 *  KamariSD_WriteFile(&sd, "log.txt", "Hello KamariTech!\n");
 *
 *  char buf[512];
 *  KamariSD_ReadFile(&sd, "log.txt", buf, sizeof(buf));
 *
 *  KamariSD_AppendFile(&sd, "log.txt", "Data baru\n");
 *
 *  KamariSD_DeleteFile(&sd, "log.txt");
 *
 *  KamariSD_MakeDir(&sd, "DATA");
 *
 *  KamariSD_DirEntry_t entries[20];
 *  uint16_t count;
 *  KamariSD_ListDir(&sd, "/", entries, 20, &count);
 *
 *  KamariSD_Info_t info;
 *  KamariSD_GetInfo(&sd, &info);
 *
 *  KamariSD_DeInit(&sd);
 * ============================================================
 */

#ifndef KAMARISD_H
#define KAMARISD_H

#include "stm32f4xx_hal.h"
#include "fatfs.h"
#include "KamariSD_Config.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef KAMARI_SD_USE_RTOS
#include "cmsis_os.h"
#endif

/* ----------------------------------------------------------
 * STATUS CODE
 * Semua fungsi mengembalikan KamariSD_Status_t
 * ---------------------------------------------------------- */
typedef enum {
    KAMARI_SD_OK            = 0,   /**< Operasi berhasil                  */
    KAMARI_SD_ERR_MOUNT     = 1,   /**< Gagal mount filesystem            */
    KAMARI_SD_ERR_OPEN      = 2,   /**< Gagal buka file                   */
    KAMARI_SD_ERR_READ      = 3,   /**< Gagal baca file                   */
    KAMARI_SD_ERR_WRITE     = 4,   /**< Gagal tulis file                  */
    KAMARI_SD_ERR_NOT_READY = 5,   /**< SD Card belum di-init / mount     */
    KAMARI_SD_ERR_PATH      = 6,   /**< Path tidak valid                  */
    KAMARI_SD_ERR_MUTEX     = 7,   /**< Gagal buat mutex (RTOS mode)      */
    KAMARI_SD_ERR_DIR       = 8,   /**< Gagal operasi directory           */
} KamariSD_Status_t;

/* ----------------------------------------------------------
 * INFO SD CARD
 * Diisi oleh KamariSD_GetInfo()
 * ---------------------------------------------------------- */
typedef struct {
    uint64_t total_bytes;   /**< Total kapasitas SD Card (bytes) */
    uint64_t free_bytes;    /**< Sisa ruang kosong (bytes)       */
    char     label[12];     /**< Volume label SD Card            */
} KamariSD_Info_t;

/* ----------------------------------------------------------
 * DIRECTORY ENTRY
 * Satu item hasil KamariSD_ListDir()
 * ---------------------------------------------------------- */
typedef struct {
    char     name[256];     /**< Nama file / folder              */
    bool     is_dir;        /**< true jika ini folder            */
    uint32_t size;          /**< Ukuran file (bytes), 0 jika dir */
} KamariSD_DirEntry_t;

/* ----------------------------------------------------------
 * INSTANCE STRUCT
 * Buat satu instance per SD Card module
 * ---------------------------------------------------------- */
typedef struct {
    SPI_HandleTypeDef *hspi;        /**< Handle SPI dari CubeMX          */
    GPIO_TypeDef      *cs_port;     /**< Port GPIO untuk CS pin           */
    uint16_t           cs_pin;      /**< Nomor pin CS                     */
    FATFS              fs;          /**< FatFs filesystem object          */
    bool               mounted;     /**< Status mount filesystem          */

#ifdef KAMARI_SD_USE_RTOS
    osMutexId_t        mutex;       /**< Mutex FreeRTOS untuk thread-safe */
#endif
} KamariSD_t;

/* ----------------------------------------------------------
 * PUBLIC API
 * ---------------------------------------------------------- */

/**
 * @brief  Inisialisasi SD Card dan mount filesystem
 * @param  sd       Pointer ke instance KamariSD_t
 * @param  hspi     Pointer ke handle SPI (contoh: &hspi2)
 * @param  cs_port  Port GPIO untuk CS (contoh: GPIOB)
 * @param  cs_pin   Pin CS (contoh: GPIO_PIN_12)
 * @retval KAMARI_SD_OK jika berhasil
 *
 * @note   Jika KAMARI_SD_USE_RTOS aktif, fungsi ini harus
 *         dipanggil di dalam FreeRTOS task, bukan di main()
 *         sebelum osKernelStart()
 */
KamariSD_Status_t KamariSD_Init(KamariSD_t *sd,
                                 SPI_HandleTypeDef *hspi,
                                 GPIO_TypeDef *cs_port,
                                 uint16_t cs_pin);

/**
 * @brief  Unmount filesystem dan release resource
 * @param  sd  Pointer ke instance KamariSD_t
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_DeInit(KamariSD_t *sd);

/**
 * @brief  Tulis data ke file (overwrite jika sudah ada)
 * @param  sd    Pointer ke instance KamariSD_t
 * @param  path  Path file (contoh: "log.txt" atau "DATA/log.txt")
 * @param  data  String data yang akan ditulis
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_WriteFile(KamariSD_t *sd,
                                      const char *path,
                                      const char *data);

/**
 * @brief  Tambah data ke akhir file (append)
 * @param  sd    Pointer ke instance KamariSD_t
 * @param  path  Path file
 * @param  data  String data yang akan ditambahkan
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_AppendFile(KamariSD_t *sd,
                                       const char *path,
                                       const char *data);

/**
 * @brief  Baca isi file ke buffer
 * @param  sd        Pointer ke instance KamariSD_t
 * @param  path      Path file
 * @param  buf       Buffer untuk menyimpan hasil baca
 * @param  buf_size  Ukuran buffer (bytes)
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_ReadFile(KamariSD_t *sd,
                                     const char *path,
                                     char *buf,
                                     uint32_t buf_size);

/**
 * @brief  Hapus file
 * @param  sd    Pointer ke instance KamariSD_t
 * @param  path  Path file yang akan dihapus
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_DeleteFile(KamariSD_t *sd,
                                       const char *path);

/**
 * @brief  Buat folder baru
 * @param  sd    Pointer ke instance KamariSD_t
 * @param  path  Path folder yang akan dibuat
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_MakeDir(KamariSD_t *sd,
                                    const char *path);

/**
 * @brief  List isi directory
 * @param  sd          Pointer ke instance KamariSD_t
 * @param  path        Path directory (gunakan "/" untuk root)
 * @param  entries     Array untuk menyimpan hasil list
 * @param  max_entries Ukuran maksimal array entries
 * @param  count       Output: jumlah entry yang ditemukan
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_ListDir(KamariSD_t *sd,
                                    const char *path,
                                    KamariSD_DirEntry_t *entries,
                                    uint16_t max_entries,
                                    uint16_t *count);

/**
 * @brief  Ambil informasi SD Card (kapasitas, label)
 * @param  sd    Pointer ke instance KamariSD_t
 * @param  info  Pointer ke struct KamariSD_Info_t
 * @retval KAMARI_SD_OK jika berhasil
 */
KamariSD_Status_t KamariSD_GetInfo(KamariSD_t *sd,
                                    KamariSD_Info_t *info);

/**
 * @brief  Cek apakah SD Card siap digunakan
 * @param  sd  Pointer ke instance KamariSD_t
 * @retval true jika sudah init dan mount berhasil
 */
bool KamariSD_IsReady(KamariSD_t *sd);

/**
 * @brief  Konversi status code ke string (untuk debug)
 * @param  status  Status code
 * @retval String deskripsi status
 */
const char* KamariSD_StatusStr(KamariSD_Status_t status);

#endif /* KAMARISD_H */
