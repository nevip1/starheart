#pragma once
#include "spi_master.h"
struct sdmmc_host_t{int slot;int max_freq_khz;};
struct sdspi_device_config_t{int host_id;int gpio_cs;};
#define SDSPI_HOST_DEFAULT() sdmmc_host_t{}
#define SDSPI_DEVICE_CONFIG_DEFAULT() sdspi_device_config_t{}
