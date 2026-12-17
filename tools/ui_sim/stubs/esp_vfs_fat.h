#pragma once
#include "driver/sdspi_host.h"
#include <stdint.h>
struct csdT{uint32_t capacity,sector_size;};
struct sdmmc_card_t{csdT csd;};
struct esp_vfs_fat_sdmmc_mount_config_t{bool format_if_mount_failed;int max_files;};
inline esp_err_t esp_vfs_fat_sdspi_mount(const char*,const sdmmc_host_t*,const sdspi_device_config_t*,const esp_vfs_fat_sdmmc_mount_config_t*,sdmmc_card_t**){return ESP_FAIL;}
inline esp_err_t esp_vfs_fat_sdcard_unmount(const char*,sdmmc_card_t*){return 0;}
