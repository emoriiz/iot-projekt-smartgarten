// Author: Tim

#ifndef RTC_H
#define RTC_H

#include "esp_err.h"

void i2c_master_init_rtc();
bool rtc_set_time();
void rtc_synchronize_time_with_api();
esp_err_t rtc_get_time_uint8(uint8_t *);
esp_err_t rtc_get_time_string(char *);
esp_err_t rtc_get_date_uint16(uint16_t *);
esp_err_t rtc_get_date_string(char *);
esp_err_t rtc_get_timestamp_string(char *);
void rtc_decode_http_request(const char *, uint16_t *);
void create_rtc_synchronize_task();

#endif