/**
 * @file    KamariSD_Config.h
 * @brief   Konfigurasi library KamariSD
 * @author  KamariTech
 * @version 1.0.0
 *
 * ============================================================
 *  CARA KONFIGURASI:
 *  1. Uncomment KAMARI_SD_USE_RTOS jika project pakai FreeRTOS
 *  2. Sesuaikan prescaler jika pakai clock berbeda
 *  3. Sesuaikan READ_BUFFER_SIZE jika butuh buffer lebih besar
 * ============================================================
 */

#ifndef KAMARISD_CONFIG_H
#define KAMARISD_CONFIG_H

/* ----------------------------------------------------------
 * RTOS SUPPORT
 * Uncomment baris di bawah jika project menggunakan FreeRTOS
 * ---------------------------------------------------------- */
// #define KAMARI_SD_USE_RTOS

/* ----------------------------------------------------------
 * SPI SPEED PRESCALER
 * Berdasarkan APB1 = 45 MHz (STM32F446RE @ 180 MHz SYSCLK)
 *
 *  /128 → 351  KHz  (untuk init SD Card, wajib < 400 KHz)
 *  /4   → 11.25 MHz (untuk transfer data setelah mount)
 * ---------------------------------------------------------- */
#define KAMARI_SD_SPI_INIT_PRESCALER    SPI_BAUDRATEPRESCALER_128
#define KAMARI_SD_SPI_DATA_PRESCALER    SPI_BAUDRATEPRESCALER_4

/* ----------------------------------------------------------
 * BUFFER SIZE
 * Ukuran buffer internal untuk operasi baca file (bytes)
 * ---------------------------------------------------------- */
#define KAMARI_SD_READ_BUFFER_SIZE      512

/* ----------------------------------------------------------
 * TIMEOUT
 * Timeout dalam milidetik untuk operasi mount & file
 * ---------------------------------------------------------- */
#define KAMARI_SD_TIMEOUT_MS            1000

#endif /* KAMARISD_CONFIG_H */
