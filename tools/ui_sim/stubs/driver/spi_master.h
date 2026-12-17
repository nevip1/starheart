#pragma once
#include <stdint.h>
typedef int esp_err_t; enum{ESP_OK=0,ESP_FAIL=-1,ESP_ERR_TIMEOUT=0x107};
enum spi_host_device_t{SPI2_HOST=1,SPI3_HOST=2};
#define SPI_DMA_CH_AUTO 3
struct spi_bus_config_t{int mosi_io_num,miso_io_num,sclk_io_num,quadwp_io_num,quadhd_io_num,data4_io_num,data5_io_num,data6_io_num,data7_io_num;int max_transfer_sz;};
inline esp_err_t spi_bus_initialize(spi_host_device_t,const spi_bus_config_t*,int){return ESP_FAIL;}
inline esp_err_t spi_bus_free(spi_host_device_t){return 0;}
inline const char* esp_err_to_name(esp_err_t){return "STUB";}
