/**
 * @file    main_example.c
 * @brief   Contoh implementasi KamariSD di STM32F446RE
 * @author  KamariTech
 *
 * ============================================================
 *  SETUP STM32CubeIDE (.ioc):
 *
 *  1. SPI2:
 *     - Mode          : Full-Duplex Master
 *     - Hardware NSS  : Disabled
 *     - Prescaler     : 128 (→ 351 KHz untuk init)
 *     - CPOL          : Low
 *     - CPHA          : 1 Edge
 *     - Data Size     : 8 Bit
 *     - First Bit     : MSB First
 *
 *  2. GPIO PB12:
 *     - Mode          : Output Push Pull
 *     - Speed         : High
 *     - Default Level : High (CS idle HIGH)
 *     - Label         : SD_CS
 *
 *  3. Middleware → FATFS:
 *     - Mode          : User-defined
 *     - (biarkan setting default)
 *
 *  4. Clock:
 *     - SYSCLK        : 180 MHz (HSE + PLL)
 *     - APB1          : 45 MHz
 *     - APB2          : 90 MHz
 * ============================================================
 */

#include "main.h"
#include "KamariSD.h"
#include <stdio.h>
#include <string.h>

/* Handle SPI dari CubeMX */
extern SPI_HandleTypeDef hspi2;

/* Instance SD Card */
KamariSD_t sd;

/**
 * @brief  Helper print via USART2 (KamariSerial / printf redirect)
 *         Ganti dengan fungsi serial yang kamu pakai
 */
static void log_print(const char *msg) {
    /* Contoh: HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100); */
    (void)msg;
}

static void log_println(const char *msg) {
    log_print(msg);
    log_print("\r\n");
}

/* ==========================================================
 * CONTOH 1: BARE-METAL (tanpa FreeRTOS)
 * Panggil langsung dari main() setelah MX_xxx_Init()
 * ========================================================== */
void Example_BareMetal(void) {

    /* ── INIT ─────────────────────────────────────────────── */
    KamariSD_Status_t status = KamariSD_Init(&sd, &hspi2, GPIOB, GPIO_PIN_12);
    if (status != KAMARI_SD_OK) {
        log_println(KamariSD_StatusStr(status));
        return;
    }
    log_println("SD Card siap!");

    /* ── INFO SD CARD ─────────────────────────────────────── */
    KamariSD_Info_t info;
    if (KamariSD_GetInfo(&sd, &info) == KAMARI_SD_OK) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Total: %llu MB | Free: %llu MB",
                 info.total_bytes / (1024*1024),
                 info.free_bytes  / (1024*1024));
        log_println(buf);
        log_println(info.label[0] ? info.label : "(no label)");
    }

    /* ── BUAT FOLDER ──────────────────────────────────────── */
    status = KamariSD_MakeDir(&sd, "DATA");
    log_println(KamariSD_StatusStr(status));

    /* ── TULIS FILE ───────────────────────────────────────── */
    status = KamariSD_WriteFile(&sd, "DATA/sensor.txt",
                                 "Timestamp,Temp,Humidity\r\n");
    log_println(KamariSD_StatusStr(status));

    /* ── APPEND DATA ──────────────────────────────────────── */
    /* Simulasi data sensor */
    char data_line[64];
    for (int i = 0; i < 5; i++) {
        snprintf(data_line, sizeof(data_line),
                 "%d,%.1f,%.1f\r\n", i * 1000, 28.5f + i, 65.0f - i);
        KamariSD_AppendFile(&sd, "DATA/sensor.txt", data_line);
    }
    log_println("Data sensor tersimpan!");

    /* ── BACA FILE ────────────────────────────────────────── */
    char read_buf[512];
    status = KamariSD_ReadFile(&sd, "DATA/sensor.txt", read_buf, sizeof(read_buf));
    if (status == KAMARI_SD_OK) {
        log_println("=== Isi sensor.txt ===");
        log_println(read_buf);
    }

    /* ── LIST DIRECTORY ───────────────────────────────────── */
    KamariSD_DirEntry_t entries[20];
    uint16_t count = 0;
    status = KamariSD_ListDir(&sd, "DATA", entries, 20, &count);
    if (status == KAMARI_SD_OK) {
        char line[300];
        log_println("=== Isi folder DATA/ ===");
        for (uint16_t i = 0; i < count; i++) {
            snprintf(line, sizeof(line), "[%s] %s (%lu bytes)",
                     entries[i].is_dir ? "DIR " : "FILE",
                     entries[i].name,
                     entries[i].size);
            log_println(line);
        }
    }

    /* ── HAPUS FILE ───────────────────────────────────────── */
    /* Uncomment jika ingin hapus file */
    // status = KamariSD_DeleteFile(&sd, "DATA/sensor.txt");
    // log_println(KamariSD_StatusStr(status));

    /* ── DEINIT ───────────────────────────────────────────── */
    KamariSD_DeInit(&sd);
    log_println("SD Card unmounted.");
}


/* ==========================================================
 * CONTOH 2: DENGAN FreeRTOS
 * Aktifkan #define KAMARI_SD_USE_RTOS di KamariSD_Config.h
 * Panggil dari dalam Task, bukan dari main() langsung
 * ========================================================== */
#ifdef KAMARI_SD_USE_RTOS

void StartSDTask(void *argument) {

    /* Wajib dipanggil di dalam task karena mutex butuh scheduler */
    KamariSD_Status_t status = KamariSD_Init(&sd, &hspi2, GPIOB, GPIO_PIN_12);
    if (status != KAMARI_SD_OK) {
        log_println(KamariSD_StatusStr(status));
        osThreadExit();
    }

    log_println("SD Card siap (RTOS mode)!");

    /* Loop task: simpan data setiap 5 detik */
    char line[64];
    uint32_t tick = 0;

    for (;;) {
        snprintf(line, sizeof(line), "%lu,28.5,65.0\r\n", tick++);
        KamariSD_AppendFile(&sd, "log.txt", line);
        osDelay(5000);
    }
}

#endif /* KAMARI_SD_USE_RTOS */
