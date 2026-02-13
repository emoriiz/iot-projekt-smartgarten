// Author: Tim

#include "sd-card.h"
#include "errno.h"
#include "globals.h"
#include "../telegram/telegram.h"
#include "../../config.h"
#include "../rtc/rtc.h"

#include <stdio.h>
#include <string.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"

#define TAG "SD-Card"
#define MAX_CHAR_SIZE 256
#define LOGGING_PERIOD 18000000 // 30 Minuten

// SPI-Pins für Lolin D32 Pro
#define SD_CARD_PIN_NUM_MISO 19
#define SD_CARD_PIN_NUM_MOSI 23
#define SD_CARD_PIN_NUM_CLK 18
#define SD_CARD_PIN_NUM_CS 4

#define MOUNT_POINT "/sdcard"

bool sd_mounted = false;
bool spi_bus_initialized = false;
sdmmc_card_t *card;
sdmmc_host_t host = SDSPI_HOST_DEFAULT();

/**
 * @brief Schreibt Daten in eine Datei
 *
 * Diese Funktion schreibt Daten in eine Datei. Falls die Datei nicht existiert, wird sie erstellt.
 * @param filepath Der Pfad zur Datei, in die geschrieben werden soll
 * @param data Die Daten, die geschrieben werden sollen
 * @return ESP_OK, wenn das Schreiben erfolgreich war, sonst ESP_FAIL
 */
esp_err_t write_file(const char *filepath, char *data)
{
    if (!sd_mounted)
    {
        ESP_LOGI(TAG, "SD-Karte nicht gemountet");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Opening file %s", filepath);

    FILE *f = fopen(filepath, "a"); // a für append --> hängt hinten an die Datei dran
    if (f == NULL)
    {
        ESP_LOGE(TAG, "Failed to open file for writing:%s (errno: %d)", strerror(errno), errno);
        return ESP_FAIL;
    }
    fprintf(f, data);
    fclose(f);
    ESP_LOGI(TAG, "File written");

    return ESP_OK;
}

/**
 * @brief Liest eine Datei aus
 *
 * Diese Funktion liest eine Datei aus und gibt den Inhalt auf der Konsole aus.
 * @param filepath Der Pfad zur Datei, die gelesen werden soll
 * @return ESP_OK, wenn das Lesen erfolgreich war, sonst ESP_FAIL
 */

esp_err_t read_file(const char *filepath)
{
    ESP_LOGI(TAG, "Reading file %s", filepath);
    FILE *f = fopen(filepath, "r");
    if (f == NULL)
    {
        ESP_LOGE(TAG, "Failed to open file for reading");
        return ESP_FAIL;
    }
    char line[MAX_CHAR_SIZE];
    while (fgets(line, sizeof(line), f) != NULL)
    {
        char *pos = strchr(line, '\n');
        if (pos)
        {
            *pos = '\0';
        }
        ESP_LOGI(TAG, "Read from file: '%s'", line);
    }
    fclose(f);
    return ESP_OK;
}

/**
 * @brief Initialisiert die SD-Karte
 *
 * Diese Funktion initialisiert die SD-Karte, indem sie den SPI-Bus konfiguriert und die SD-Karte mountet.
 * Falls das Mounten fehlschlägt, wird die Funktion beendet.
 *
 */
void sd_card_init()
{
    esp_err_t ret;
    ESP_LOGI(TAG, "Mounting SD card...");

    // Mount-Konfiguration
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = true,
        .max_files = 10,
        .allocation_unit_size = 16 * 1024};

    // SPI-Bus konfigurieren
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = SD_CARD_PIN_NUM_MOSI,
        .miso_io_num = SD_CARD_PIN_NUM_MISO,
        .sclk_io_num = SD_CARD_PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000};

    // SPI-Bus initialisieren
    if (!spi_bus_initialized)
    {
        // SPI-Bus nur einmal initialisieren
        esp_err_t ret = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(ret));
            return;
        }
        spi_bus_initialized = true; // Markiere den SPI-Bus als initialisiert
    }
    else
    {
        ESP_LOGI(TAG, "SPI bus already initialized");
    }

    // Pull-up-Widerstand für CS-Pin aktivieren
    gpio_set_pull_mode(SD_CARD_PIN_NUM_CS, GPIO_PULLUP_ONLY);

    // SD-Kartenslot konfigurieren
    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = SD_CARD_PIN_NUM_CS;
    slot_config.host_id = host.slot;

    // SD-Karte deaktivieren, um alte Zustände zu vermeiden
    gpio_set_level(SD_CARD_PIN_NUM_CS, 1);
    vTaskDelay(pdMS_TO_TICKS(10));

    // SPI-Takt auf 1 MHz reduzieren
    host.max_freq_khz = 1000;

    // SD-Karte mounten
    ret = esp_vfs_fat_sdspi_mount(MOUNT_POINT, &host, &slot_config, &mount_config, &card);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "SD card mounted successfully!");
        sd_mounted = true;
        sdmmc_card_print_info(stdout, card);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to mount SD card: %s", esp_err_to_name(ret));
        sd_mounted = false;
        card = NULL; // Setze den Zeiger auf NULL, wenn das Mounten fehlschlägt
        return;
    }
}

/**
 * @brief Unmountet die SD-Karte
 *
 * Diese Funktion unmountet die SD-Karte, gibt den SPI-Bus frei und setzt die Flags für die SD-Karte auf fals.
 */
void sd_card_unmount()
{
    // SD-Karte unmounten
    esp_vfs_fat_sdcard_unmount("/sdcard", card);
    spi_bus_free(host.slot);
    spi_bus_initialized = false;
    sd_mounted = false;
    ESP_LOGI(TAG, "SD-Card unmounted.\n");
}

/**
 * @brief Schreibt die Sensordaten auf die SD-Karte
 *
 * Diese Funktion schreibt die Sensordaten auf die SD-Karte. Die Sensordaten werden in einem JSON-Format
 * gespeichert. Der Dateiname ist das aktuelle Datum. Als Logging-Zeitpunkt wird die aktuelle Zeit im hh:mm Format verwendet.
 * @param sensor_data Die Sensordaten, die auf die SD-Karte geschrieben werden sollen
 */
void sd_card_write_sensor_data(global_sensor_data_t sensor_data)
{
    if (!sd_mounted)
    {
        ESP_LOGE(TAG, "SD-Card not mounted");
        return;
    }
    char data[256];
    char timestamp_buffer[16];
    char date_buffer[13];
    char filepath[64];
    rtc_get_time_string(timestamp_buffer);
    rtc_get_date_string(date_buffer);
    timestamp_buffer[strlen(timestamp_buffer - 3)] = '\0';
    snprintf(filepath, sizeof(filepath), "/sdcard/%s.jsonl", date_buffer);
    ESP_LOGI(TAG, "%s", filepath);
    snprintf(data, sizeof(data), "{\"timestamp\": \"%s\",\"temperature\": %.2f, \"humidity\": %.2f, \"water_quality\": %.2f, \"water_level_main_tank\": %.1f, \"water_level_spare_tank\": %.1f}\n", timestamp_buffer, sensor_data.temperature, sensor_data.humidity, sensor_data.water_quality, sensor_data.water_level_main_tank, sensor_data.water_level_spare_tank);
    ESP_LOGI(TAG, "Data: %s", data);
    write_file(filepath, data);
}

/**
 * @brief Überprüft, ob die SD-Karte verfügbar ist
 *
 * Diese Funktion überprüft, ob die SD-Karte verfügbar ist, indem sie den Status der Karte abfragt und
 * versucht eine Datei zu öffnen.
 * @return true, wenn die SD-Karte verfügbar ist, sonst false
 */
bool sd_card_available()
{
    // Überprüfe, ob die Karte gemountet wurde und der Zeiger gültig ist
    if (!sd_mounted || card == NULL)
    {
        ESP_LOGE(TAG, "SD-Card not mounted or card pointer is invalid");
        return false;
    }

    // Überprüfe den SD-Kartenstatus
    esp_err_t status = sdmmc_get_status(card);
    ESP_LOGI(TAG, "Status: %s", esp_err_to_name(status));
    if (status != ESP_OK)
    {
        ESP_LOGE(TAG, "SD-Card not available");
        return false;
    }

    // Datei öffnen, um die Verfügbarkeit zu testen
    FILE *f = fopen("/sdcard/test.txt", "r");
    if (f == NULL)
    {
        ESP_LOGE(TAG, "Failed to open file for reading");
        return false;
    }
    fclose(f);
    ESP_LOGI(TAG, "SD-Card available");
    return true;
}

/**
 * @brief Task, der periodisch die Daten aus dem SD-Card liest
 *
 * Diese Funktion prüft, ob die SD-Karte verfügbar ist. Falls ja, loggt sie die aktuellen Sensordaten
 * auf der SD-Karte. Falls nein, wird versucht die SD-Karte neu zu mounten. Nach dem Loggen wird die SD-Karte
 * wieder unmounted.
 */
void datalogging_task()
{
    sd_card_init();
    while (1)
    {
        if (!sd_card_available())
        {
            ESP_LOGI(TAG, "SD-Card not available, try remount..");
            send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "SD-Card not available, try remount..");
            sd_card_unmount();
            sd_card_init();
            vTaskDelay(pdMS_TO_TICKS(LOGGING_PERIOD));
            continue;
        }
        if (sd_mounted)
        {
            sd_card_write_sensor_data(global_sensor_data);
            ESP_LOGI(TAG, "Data logged");
        }
        vTaskDelay(pdMS_TO_TICKS(LOGGING_PERIOD)); // 30 Minuten warten bis nächster Log
    }
}

void create_data_logging_task()
{
    xTaskCreate(datalogging_task, "log_data", 8192, NULL, 3, NULL);
}