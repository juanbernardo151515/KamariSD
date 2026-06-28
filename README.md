# KamariSD Library
**SD Card via SPI untuk STM32F446RE**  
*by KamariTech — v1.0.0*

---

## Deskripsi

KamariSD adalah library wrapper HAL-style di atas FatFs untuk membaca dan menulis SD Card via SPI pada STM32F446RE. Dirancang simpel, instance-based, dan opsional thread-safe dengan FreeRTOS.

---

## Wiring

```
SD Card Module    STM32F446RE Nucleo
──────────────    ──────────────────
VCC       →       3.3V
GND       →       GND
MOSI      →       PC1  (SPI2_MOSI, AF5)
MISO      →       PC2  (SPI2_MISO, AF5)
SCK       →       PB10 (SPI2_SCK,  AF5)
CS        →       PB12 (GPIO Output)
```

> ⚠️ Pastikan modul SD Card menggunakan **level 3.3V**. Jika modul membutuhkan 5V, pastikan ada level shifter agar pin STM32 tidak rusak.

---

## Struktur File

```
KamariSD/
├── KamariSD_Config.h   ← Konfigurasi (edit di sini)
├── KamariSD.h          ← Header API publik
├── KamariSD.c          ← Implementasi library
└── main_example.c      ← Contoh penggunaan
```

---

## Setup STM32CubeIDE

### 1. SPI2
```
Connectivity → SPI2
  Mode              : Full-Duplex Master
  Hardware NSS      : Disabled
  Prescaler         : 128  (→ 351 KHz, untuk init SD Card)
  CPOL              : Low
  CPHA              : 1 Edge
  Data Size         : 8 Bit
  First Bit         : MSB First
```

### 2. GPIO PB12 (CS Pin)
```
PB12
  Mode              : GPIO_Output
  Output level      : High  (CS idle HIGH)
  Speed             : High
  User Label        : SD_CS
```

### 3. FatFs Middleware
```
Middleware & Software Packs → FATFS
  Mode              : User-defined
  (setting lain biarkan default)
```

### 4. Clock (opsional, jika belum 180 MHz)
```
Clock Configuration
  SYSCLK            : 180 MHz
  APB1 Prescaler    : /4  → 45 MHz
  APB2 Prescaler    : /2  → 90 MHz
```

---

## Konfigurasi Library

Edit `KamariSD_Config.h` sesuai kebutuhan:

```c
// Aktifkan jika project pakai FreeRTOS
// #define KAMARI_SD_USE_RTOS

// Kecepatan SPI (APB1 = 45 MHz)
#define KAMARI_SD_SPI_INIT_PRESCALER    SPI_BAUDRATEPRESCALER_128  // 351 KHz
#define KAMARI_SD_SPI_DATA_PRESCALER    SPI_BAUDRATEPRESCALER_4    // 11.25 MHz

// Buffer baca file (bytes)
#define KAMARI_SD_READ_BUFFER_SIZE      512

// Timeout operasi (ms)
#define KAMARI_SD_TIMEOUT_MS            1000
```

---

## API Reference

### Init & DeInit

```c
// Inisialisasi SD Card dan mount filesystem
KamariSD_Status_t KamariSD_Init(KamariSD_t *sd,
                                 SPI_HandleTypeDef *hspi,
                                 GPIO_TypeDef *cs_port,
                                 uint16_t cs_pin);

// Unmount filesystem dan release resource
KamariSD_Status_t KamariSD_DeInit(KamariSD_t *sd);
```

### File Operations

```c
// Tulis file (overwrite jika sudah ada)
KamariSD_Status_t KamariSD_WriteFile(KamariSD_t *sd, const char *path, const char *data);

// Tambah data ke akhir file
KamariSD_Status_t KamariSD_AppendFile(KamariSD_t *sd, const char *path, const char *data);

// Baca isi file ke buffer
KamariSD_Status_t KamariSD_ReadFile(KamariSD_t *sd, const char *path,
                                     char *buf, uint32_t buf_size);

// Hapus file
KamariSD_Status_t KamariSD_DeleteFile(KamariSD_t *sd, const char *path);
```

### Directory Operations

```c
// Buat folder baru (OK jika folder sudah ada)
KamariSD_Status_t KamariSD_MakeDir(KamariSD_t *sd, const char *path);

// List isi directory
KamariSD_Status_t KamariSD_ListDir(KamariSD_t *sd, const char *path,
                                    KamariSD_DirEntry_t *entries,
                                    uint16_t max_entries, uint16_t *count);
```

### Info & Utility

```c
// Ambil informasi SD Card
KamariSD_Status_t KamariSD_GetInfo(KamariSD_t *sd, KamariSD_Info_t *info);

// Cek apakah SD Card siap
bool KamariSD_IsReady(KamariSD_t *sd);

// Konversi status ke string (untuk debug)
const char* KamariSD_StatusStr(KamariSD_Status_t status);
```

### Status Code

| Status | Nilai | Keterangan |
|--------|-------|------------|
| `KAMARI_SD_OK` | 0 | Operasi berhasil |
| `KAMARI_SD_ERR_MOUNT` | 1 | Gagal mount filesystem |
| `KAMARI_SD_ERR_OPEN` | 2 | Gagal buka file |
| `KAMARI_SD_ERR_READ` | 3 | Gagal baca file |
| `KAMARI_SD_ERR_WRITE` | 4 | Gagal tulis file |
| `KAMARI_SD_ERR_NOT_READY` | 5 | SD Card belum init/mount |
| `KAMARI_SD_ERR_PATH` | 6 | Path tidak valid |
| `KAMARI_SD_ERR_MUTEX` | 7 | Gagal buat mutex (RTOS) |
| `KAMARI_SD_ERR_DIR` | 8 | Gagal operasi directory |

---

## Contoh Penggunaan

### Bare-Metal

```c
#include "KamariSD.h"

KamariSD_t sd;

int main(void) {
    // ... MX_xxx_Init() ...

    KamariSD_Init(&sd, &hspi2, GPIOB, GPIO_PIN_12);

    KamariSD_MakeDir(&sd, "DATA");
    KamariSD_WriteFile(&sd, "DATA/log.txt", "Hello KamariTech!\r\n");
    KamariSD_AppendFile(&sd, "DATA/log.txt", "Data ke-2\r\n");

    char buf[512];
    KamariSD_ReadFile(&sd, "DATA/log.txt", buf, sizeof(buf));

    KamariSD_DeInit(&sd);
    while(1) {}
}
```

### Dengan FreeRTOS

```c
// 1. Uncomment di KamariSD_Config.h:
//    #define KAMARI_SD_USE_RTOS

// 2. Panggil Init di dalam task:
void StartSDTask(void *argument) {
    KamariSD_Init(&sd, &hspi2, GPIOB, GPIO_PIN_12);

    for (;;) {
        KamariSD_AppendFile(&sd, "log.txt", "data\r\n");
        osDelay(1000);
    }
}
```

> ⚠️ **Penting (RTOS):** `KamariSD_Init()` harus dipanggil di **dalam task**, bukan di `main()` sebelum `osKernelStart()`, karena mutex membutuhkan scheduler sudah berjalan.

---

## Penjelasan Teknis

### Kenapa SPI Lambat Saat Init?

Protokol SD Card mengharuskan komunikasi pertama menggunakan clock **di bawah 400 KHz**. Ini adalah standar dari spesifikasi SD Card untuk fase inisialisasi. Setelah berhasil, kecepatan bisa dinaikkan.

```
APB1 = 45 MHz
  /128 → 351 KHz  ← dipakai saat init
  /4   → 11.25 MHz ← dipakai setelah mount berhasil
```

### Bagaimana Speed Switch Bekerja?

Library memanipulasi register `SPI_CR1` secara langsung untuk mengganti prescaler tanpa perlu reinit SPI peripheral:

```c
CLEAR_BIT(hspi->Instance->CR1, SPI_CR1_BR);   // clear bit [5:3]
SET_BIT(hspi->Instance->CR1, prescaler);        // set prescaler baru
```

Ini aman dan umum digunakan di library embedded profesional.

### Bagaimana Mutex Bekerja?

Setiap fungsi yang akses SD Card akan:
1. `osMutexAcquire()` — tunggu giliran
2. Lakukan operasi SD Card
3. `osMutexRelease()` — lepas giliran

Sehingga jika 2 task FreeRTOS memanggil fungsi KamariSD bersamaan, tidak akan terjadi data corrupt.

---

## Catatan

- SD Card harus diformat **FAT32** sebelum digunakan
- Ukuran file single read dibatasi `KAMARI_SD_READ_BUFFER_SIZE` (default 512 bytes)
- Path bersifat case-insensitive di FAT32
- Folder root diakses dengan `"/"`

---

*KamariTech — github.com/juanbernardo151515*
