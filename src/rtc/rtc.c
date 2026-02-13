// Author: Tim

#include <stdio.h>
#include "driver/i2c.h"
#include "rtc.h"
#include "../httpclient/httpclient.h"
#include "cJSON.h"
#include "esp_log.h"
#include "esp_err.h"
#include "../globals.h"
#include <stdint.h>

// I2C-Konfiguration
#define I2C_MASTER_SDA GPIO_NUM_21
#define I2C_MASTER_SCL GPIO_NUM_22
#define I2C_MASTER_FREQ_HZ 100000
#define I2C_MASTER_PORT I2C_NUM_0
#define SYNCHRONIZE_PERIOD 3600 // Angabe entspricht Sekunden, ungefähr 1 Stunde

// DS1307 Adresse
#define DS1307_ADDRESS 0x68

static const char *TAG = "RTC service";

// BCD zu Dezimal konvertieren
uint8_t bcd_to_decimal(uint8_t bcd)
{
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

/**
 * @brief Konvertiert eine Dezimalzahl in BCD (Binary-Coded Decimal).
 *
 * @param val Die zu konvertierende Dezimalzahl.
 * @return Die BCD-Darstellung der Dezimalzahl.
 */
uint8_t decimal_to_bcd(uint8_t val)
{
    return ((val / 10) << 4) | (val % 10);
}

/**
 * @brief Initialisiert den I2C-Master für die RTC-Kommunikation.
 */
void i2c_master_init_rtc()
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA,
        .scl_io_num = I2C_MASTER_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_param_config(I2C_MASTER_PORT, &conf));
    // ESP_ERROR_CHECK(i2c_driver_install(I2C_MASTER_PORT, conf.mode, 0, 0, 0));
}

/**
 * @brief Synchronisiert die Zeit der DS1307 RTC mit einer API.
 */
void rtc_synchronize_time_with_api()
{
    char url[] = "https://timeapi.io/api/time/current/zone?timeZone=Europe%2FBerlin";
    connect_http_client(url, RTC);
}

/**
 * @brief Setzt die Zeit der DS1307 RTC mit den gegebenen API-Daten.
 *
 * @param api_data Ein Array von uint16_t, das die Zeitdaten enthält.
 * @return true, wenn die Zeit erfolgreich gesetzt wurde, andernfalls false.
 */
bool rtc_set_time(uint16_t *api_data)
{
    uint8_t data[8];
    ESP_LOGI("APIVALUES", "%d.%d.%d", api_data[3], api_data[4], api_data[5]);
    data[0] = 0x00;                               // Startadresse
    data[1] = decimal_to_bcd(api_data[2]);        // Sekunden
    data[2] = decimal_to_bcd(api_data[1]);        // Minuten
    data[3] = decimal_to_bcd(api_data[0]);        // Stunden (24-Stunden-Modus)
    data[4] = decimal_to_bcd(2);                  // Wochentag
    data[5] = decimal_to_bcd(api_data[3]);        // Tag
    data[6] = decimal_to_bcd(api_data[4]);        // Monat
    data[7] = decimal_to_bcd(api_data[5] - 2000); // Jahr (2023)

    data[1] &= 0x7F; // CH(CLock-Halt)-Bit deaktivieren, damit die Uhr läuft, wenn true RTC angehalten

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, data, sizeof(data), true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT, cmd, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK)
    {
        ESP_LOGI(TAG, "I2C read error: %s\n", esp_err_to_name(ret));
        ESP_LOGI(TAG, "Couldnt set time");
        return false;
    }
    i2c_cmd_link_delete(cmd);
    return true;
}

/**
 * @brief Liest den aktuellen Zeitstempel von der DS1307 RTC und gibt ihn als String zurück.
 *
 * @param timestamp_buffer Ein Puffer, in dem der Zeitstempel als String gespeichert wird.
 *                         Benötigte Größe: 26 Zeichen.
 */
esp_err_t rtc_get_timestamp_string(char *timestamp_buffer)
{
    uint8_t data[7];
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, 0x00, true); // Start bei Register 0x00
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, sizeof(data), I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT, cmd, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK)
    {
        printf("I2C read error: %s\n", esp_err_to_name(ret));
        snprintf(timestamp_buffer, 26, "01.01.1970T00:00:00Z");
        return ret;
    }
    i2c_cmd_link_delete(cmd);

    // BCD → Dezimal konvertieren
    uint8_t seconds = bcd_to_decimal(data[0] & 0x7F); // CH-Bit ignorieren
    uint8_t minutes = bcd_to_decimal(data[1] & 0x7F); // CH-Bit ignorieren
    uint8_t hours = bcd_to_decimal(data[2] & 0x3F);
    uint8_t days = bcd_to_decimal(data[4]);
    uint8_t month = bcd_to_decimal(data[5]);
    uint8_t year = bcd_to_decimal(data[6]);
    uint16_t year16 = year + 2000;
    // Ergebnis formatieren
    snprintf(timestamp_buffer, 26, "%02d.%02d.%04dT%02d:%02d:%02dZ", days, month, year16, hours, minutes, seconds);
    return ret;
}

/**
 * @brief Liest die aktuelle Zeit von der DS1307 RTC und gibt sie als String zurück.
 *
 * @param time_buffer Ein Puffer, in dem die Zeit als String gespeichert wird.
 *                    Benötigte Größe: 16 Zeichen.
 */
esp_err_t rtc_get_time_string(char *time_buffer)
{
    uint8_t data[7];
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, 0x00, true); // Start bei Register 0x00
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, sizeof(data), I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT, cmd, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C read error get time string: %s\n", esp_err_to_name(ret));
        snprintf(time_buffer, 16, "00:00:00");
        return ret;
    }
    i2c_cmd_link_delete(cmd);

    // BCD → Dezimal konvertieren
    uint8_t seconds = bcd_to_decimal(data[0] & 0x7F); // CH-Bit ignorieren
    uint8_t minutes = bcd_to_decimal(data[1] & 0x7F);
    uint8_t hours = bcd_to_decimal(data[2] & 0x3F);

    // Ergebnis formatieren
    snprintf(time_buffer, 16, "%02d:%02d:%02d", hours, minutes, seconds);
    return ret;
}

/**
 * @brief Liest die aktuelle Zeit von der DS1307 RTC und gibt sie als uint8_t-Array zurück.
 *
 * @param time_buffer Ein Puffer, in dem die Zeit als uint8_t-Array gespeichert wird.
 *                    Benötigte Größe: 3 Elemente.
 */
esp_err_t rtc_get_time_uint8(uint8_t *time_buffer)
{
    uint8_t data[7];
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, 0x00, true); // Start bei Register 0x00
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, sizeof(data), I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT, cmd, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C read error get time int: %s\n", esp_err_to_name(ret));
        time_buffer[0] = 0;
        time_buffer[1] = 0;
        time_buffer[2] = 0;
        return ret;
    }
    i2c_cmd_link_delete(cmd);

    // BCD → Dezimal konvertieren
    uint8_t seconds = bcd_to_decimal(data[0] & 0x7F); // CH-Bit ignorieren
    uint8_t minutes = bcd_to_decimal(data[1] & 0x7F);
    uint8_t hours = bcd_to_decimal(data[2] & 0x3F);

    time_buffer[0] = hours;
    time_buffer[1] = minutes;
    time_buffer[2] = seconds;
    return ret;
}

/**
 * @brief Liest das aktuelle Datum von der DS1307 RTC und gibt es als String zurück.
 *
 * @param date_buffer Ein Puffer, in dem das Datum als String gespeichert wird.
 *                    Benötigte Größe: 13 Zeichen.
 */
esp_err_t rtc_get_date_string(char *date_buffer)
{
    uint8_t data[7];
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, 0x00, true); // Start bei Register 0x00
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, sizeof(data), I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT, cmd, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C read error get date string: %s\n", esp_err_to_name(ret));
        snprintf(date_buffer, 13, "01.01.1970");
        return ret;
    }
    i2c_cmd_link_delete(cmd);

    // BCD → Dezimal konvertieren
    uint8_t days = bcd_to_decimal(data[4]); // CH-Bit ignorieren
    uint8_t month = bcd_to_decimal(data[5]);
    uint8_t year = bcd_to_decimal(data[6]);
    uint16_t year16 = year + 2000;
    // Ergebnis formatieren
    snprintf(date_buffer, 13, "%02d.%02d.%04d", days, month, year16);
    return ret;
}

/**
 * @brief Liest das aktuelle Datum von der DS1307 RTC und gibt es als uint16_t-Array zurück.
 *
 * @param date_buffer Ein Puffer, in dem das Datum als uint16_t-Array gespeichert wird.
 *                    Benötigte Größe: 3 Elemente.
 */
esp_err_t rtc_get_date_uint16(uint16_t *date_buffer)
{
    uint8_t data[7];
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, 0x00, true); // Start bei Register 0x00
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS1307_ADDRESS << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, sizeof(data), I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT, cmd, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C read error get date int: %s\n", esp_err_to_name(ret));
        date_buffer[0] = 1;
        date_buffer[1] = 1;
        date_buffer[2] = 1970;
        return ret;
    }
    i2c_cmd_link_delete(cmd);

    // BCD → Dezimal konvertieren
    uint8_t days = bcd_to_decimal(data[4]); // CH-Bit ignorieren
    uint8_t month = bcd_to_decimal(data[5]);
    uint8_t year = bcd_to_decimal(data[6]);

    date_buffer[0] = days;
    date_buffer[1] = month;
    date_buffer[2] = year + 2000;
    return ret;
}

/**
 * @brief Dekodiert eine HTTP-Anfrage und extrahiert die Zeitdaten.
 *
 * @param json_string Der JSON-String der HTTP-Anfrage.
 * @param api_data Ein Array von uint16_t, in dem die extrahierten Zeitdaten gespeichert werden.
 *                 Benötigte Größe: 6 Elemente.
 */
void rtc_decode_http_request(const char *json_string, uint16_t *api_data)
{
    // Parsen und Kontrolle ob erfolgreich
    cJSON *json = cJSON_Parse(json_string);
    if (json == NULL)
    {
        ESP_LOGI(TAG, "Error while parsing the JSON string");
        return;
    }

    // Zeitwerte auslesen
    cJSON *hours = cJSON_GetObjectItemCaseSensitive(json, "hour");
    cJSON *minutes = cJSON_GetObjectItemCaseSensitive(json, "minute");
    cJSON *seconds = cJSON_GetObjectItemCaseSensitive(json, "seconds");
    cJSON *days = cJSON_GetObjectItemCaseSensitive(json, "day");
    cJSON *months = cJSON_GetObjectItemCaseSensitive(json, "month");
    cJSON *years = cJSON_GetObjectItemCaseSensitive(json, "year");

    if (cJSON_IsNumber(hours))
    {
        ESP_LOGI(TAG, "Stunden: %2d", hours->valueint);
        api_data[0] = hours->valueint;
    }
    else
    {
        ESP_LOGE(TAG, "Error: Key 'hour' not found");
    }
    if (cJSON_IsNumber(minutes))
    {
        ESP_LOGI(TAG, "Minuten: %2d", minutes->valueint);
        api_data[1] = minutes->valueint;
    }
    else
    {
        ESP_LOGE(TAG, "Error: Key 'minute' not found");
    }
    if (cJSON_IsNumber(seconds))
    {
        ESP_LOGI(TAG, "Sekunden: %2d", seconds->valueint);
        api_data[2] = seconds->valueint;
    }
    else
    {
        ESP_LOGE(TAG, "Error: Key 'seconds' not found");
    }
    if (cJSON_IsNumber(days))
    {
        ESP_LOGI(TAG, "Tage: %2d", days->valueint);
        api_data[3] = days->valueint;
    }
    else
    {
        ESP_LOGE(TAG, "Error: Key 'day' not found");
    }
    if (cJSON_IsNumber(months))
    {
        ESP_LOGI(TAG, "Monat: %2d", months->valueint);
        api_data[4] = months->valueint;
    }
    else
    {
        ESP_LOGE(TAG, "Error: Key 'month' not found");
    }
    if (cJSON_IsNumber(years))
    {
        ESP_LOGI(TAG, "Jahr: %4d", years->valueint);
        api_data[5] = years->valueint;
    }
    else
    {
        ESP_LOGE(TAG, "Error: Key 'year' not found");
    }
    cJSON_Delete(json);
}

/**
 * @brief Task zur periodischen Synchronisierung der RTC-Zeit mit einer API.
 */
void rtc_synchronize_task()
{
    while (true)
    {
        rtc_synchronize_time_with_api();
        vTaskDelay(pdMS_TO_TICKS(SYNCHRONIZE_PERIOD * 1000));
    }
}

/**
 * @brief Erstellt und startet den Task zur periodischen Synchronisierung der RTC-Zeit.
 */
void create_rtc_synchronize_task()
{
    if (xTaskCreate(rtc_synchronize_task, "rtc_task", 6144, NULL, 6, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "task could not be created");
    }
}
