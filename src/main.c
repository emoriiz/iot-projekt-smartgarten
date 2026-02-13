#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_http_client.h"
#include "esp_http_server.h"

#include "./rtc/rtc.h"
#include "./webserver/webserver.h"
#include "./telegram/telegram.h"
#include "./wifi/wifi.h"
#include "./httpclient/httpclient.h"
#include "./environmental_sensor/environmental_sensor.h"
#include "./waterlevel_sensor_main_tank/waterlevel_sensor_main_tank.h"
#include "./waterlevel_sensor_spare_tank/waterlevel_sensor_spare_tank.h"
#include "./light/light.h"
#include "./pump/pump.h"
#include "./tds_sensor/tds_sensor.h"
#include "globals.h"
#include "../config.h"
#include "./data-logging/sd-card.h"

#define NOTIFICATION_INTERVAL pdMS_TO_TICKS(60000 * global_sensor_config.deviating_measured_values_notification_interval)

static const char *WIFI_TAG = "wifi service";
static const char *ENVIRONMENTAL_SENSOR_TAG = "Environmental sensor";
static const char *SENSOR_MAIN_TAG = "Sesnor Main Task";
bool environmental_sensor_initialised = false;

TickType_t last_temp_alert_time = 0;
TickType_t last_humidity_alert_time = 0;
TickType_t last_tds_alert_time = 0;
TickType_t last_waterlevel_main_alert_time = 0;
TickType_t last_waterlevel_spare_alert_time = 0;

/**
 * Author: Nico
 * @brief Task zur Messung und Handhabung von Sensordaten.
 *
 * Diese Funktion führt kontinuierlich Messungen von Temperatur, Luftfeuchtigkeit,
 * Wasserstand im Haupt- und Reservetank sowie der Wasserqualität (TDS) durch.
 * Bei Überschreitung der definierten Grenzwerte werden Benachrichtigungen über Telegram gesendet und
 * entsprechende Maßnahmen ergriffen.
 *
 * - Temperatur: Wenn die Temperatur unter oder über den definierten Grenzwerten liegt,
 *   wird eine Benachrichtigung gesendet.
 * - Luftfeuchtigkeit: Wenn die Luftfeuchtigkeit unter oder über den definierten Grenzwerten liegt,
 *   wird eine Benachrichtigung gesendet.
 * - Wasserqualität (TDS): Wenn der TDS-Wert unter oder über den definierten Grenzwerten liegt,
 *   wird eine Benachrichtigung gesendet.
 * - Wasserstand im Haupttank: Wenn der Wasserstand unter dem definierten Minimum liegt,
 *   wird der Haupttank nachgefüllt und eine Benachrichtigung gesendet. Wenn der Wasserstand
 *   über dem definierten Maximum liegt, wird ebenfalls eine Benachrichtigung gesendet.
 * - Wasserstand im Reservetank: Wenn der Wasserstand unter oder über den definierten Grenzwerten liegt,
 *   wird eine Benachrichtigung gesendet.
 *
 * Die Funktion wartet 10 Sekunden zwischen den Messungen.
 */
void measure_and_handle_sensor_data_task()
{
    while (1)
    {
        if (environmental_sensor_initialised)
        {
            measure_temperature_and_humidity();
        }

        check_waterlevel_main_tank();
        check_waterlevel_spare_tank();

        measure_tds();

        TickType_t current_time = xTaskGetTickCount();

        if (global_sensor_data.temperature <= global_sensor_config.temperature_min)
        {
            if (last_temp_alert_time == 0 || current_time - last_temp_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Temperature too low");
                last_temp_alert_time = current_time;
            }
        }
        else if (global_sensor_data.temperature >= global_sensor_config.temperature_max)
        {
            if (last_temp_alert_time == 0 || current_time - last_temp_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Temperature too high");
                last_temp_alert_time = current_time;
            }
        }
        else
        {
            // Falls Temperatur wieder normal, Timer zurücksetzen
            last_temp_alert_time = 0;
        }

        if (global_sensor_data.humidity <= global_sensor_config.humidity_min)
        {
            if (last_humidity_alert_time == 0 || current_time - last_humidity_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Humidity too low");
                last_humidity_alert_time = current_time;
            }
        }
        else if (global_sensor_data.humidity >= global_sensor_config.humidity_max)
        {
            if (last_humidity_alert_time == 0 || current_time - last_humidity_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Humidity too high");
                last_humidity_alert_time = current_time;
            }
        }
        else
        {
            // Falls Luftfeuchtigkeit wieder normal, Timer zurücksetzen
            last_humidity_alert_time = 0;
        }

        if (global_sensor_data.water_quality <= global_sensor_config.waterquality_min)
        {
            if (last_tds_alert_time == 0 || current_time - last_tds_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Water quality (TDS) too low");
                last_tds_alert_time = current_time;
            }
        }
        else if (global_sensor_data.water_quality >= global_sensor_config.waterquality_max)
        {
            if (last_tds_alert_time == 0 || current_time - last_tds_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Water quality (TDS) too high");
                last_tds_alert_time = current_time;
            }
        }
        else
        {
            // Falls TDS Wert wieder normal, Timer zurücksetzen
            last_tds_alert_time = 0;
        }

        if (global_sensor_data.water_level_main_tank <= global_sensor_config.waterlevel_main_tank_min)
        {
            if (last_waterlevel_main_alert_time == 0 || current_time - last_waterlevel_main_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Waterlevel in main tank too low");
                // hier Füllt er das Hauptbecken bis es voll ist oder der Reservetank leer ist -> möglicherweise werden hier mehrere Sekunden gewartet
                refill_main_tank();

                last_waterlevel_main_alert_time = current_time;
            }
        }
        else if (global_sensor_data.water_level_main_tank > global_sensor_config.waterlevel_main_tank_max)
        {
            if (last_waterlevel_main_alert_time == 0 || current_time - last_waterlevel_main_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Waterlevel in main tank too high");
                last_waterlevel_main_alert_time = current_time;
            }
        }
        else
        {
            // Falls Wasserstand wieder normal, Timer zurücksetzen
            last_waterlevel_main_alert_time = 0;
        }

        if (global_sensor_data.water_level_spare_tank <= global_sensor_config.waterlevel_spare_tank_min)
        {
            if (last_waterlevel_spare_alert_time == 0 || current_time - last_waterlevel_spare_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Waterlevel in spare tank too low");
                last_waterlevel_spare_alert_time = current_time;
            }
        }
        else if (global_sensor_data.water_level_spare_tank > global_sensor_config.waterlevel_spare_tank_max)
        {
            if (last_waterlevel_spare_alert_time == 0 || current_time - last_waterlevel_spare_alert_time >= NOTIFICATION_INTERVAL)
            {
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Waterlevel in spare tank too high");
                last_waterlevel_spare_alert_time = current_time;
            }
        }
        else
        {
            // Falls Wasserstand wieder normal, Timer zurücksetzen
            last_waterlevel_spare_alert_time = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(10000)); // 10 Sekunden warten
    }
}

/**
 * @brief Hauptanwendungsfunktion, die verschiedene Systemkomponenten initialisiert und Tasks erstellt.
 *
 * Diese Funktion führt die folgenden Schritte aus:
 * - Wartet 5 Sekunden, um sicherzustellen, dass das System vollständig gestartet ist.
 * - Initialisiert den NVS (Non-Volatile Storage), der für WiFi benötigt wird.
 * - Initialisiert das WiFi und startet die WiFi-Überprüfungstask.
 * - Initialisiert den Webserver und erstellt die entsprechende Task.
 * - Initialisiert den BME680-Umweltsensor.
 * - Initialisiert die I2C-Schnittstelle für die RTC (Real-Time Clock) und erstellt die Synchronisierungstask.
 * - Initialisiert den Telegram-Bot und erstellt die Polling-Task.
 * - Erstellt die Beleuchtungstask.
 * - Initialisiert die Pumpe.
 * - Initialisiert die I2C-Schnittstelle für die Wasserstandssensoren des Reservetanks und des Haupttanks.
 * - Initialisiert den TDS-Sensor (Total Dissolved Solids).
 * - Erstellt die Task zur Messung und Handhabung der Sensordaten.
 */
void app_main(void)
{
    vTaskDelay(pdMS_TO_TICKS(5000));

    // Initialize NVS, needed for WiFi
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // WIFI
    wifi_init_sta();
    start_wifi_check_task();

    vTaskDelay(pdMS_TO_TICKS(5000));

    // BME680-Sensor initialisieren
    if (init_environmental_sensor())
    {
        environmental_sensor_initialised = true;
    }
    else
    {
        ESP_LOGE(ENVIRONMENTAL_SENSOR_TAG, "Could not initialize BME680 sensor");
    }

    // RTC
    i2c_master_init_rtc();
    rtc_synchronize_time_with_api();
    create_rtc_synchronize_task();

    vTaskDelay(pdMS_TO_TICKS(5000)); // 5 Sekunden warten

    // SD-Card
    create_data_logging_task();

    // Webserver
    httpd_handle_t server = NULL;
    server = webserver_init();
    ESP_LOGI(WIFI_TAG, "WEB SERVER INITIALIZED");
    create_webserver_task(server);

    // Telegram
    init_telegram_bot_url();
    create_telegram_polling_task();

    // Beleuchtung
    create_light_task();

    // Pumpe
    init_pump();

    // I2C initialisieren Wasserstandssensor Reservetank
    init_i2c_waterlevel_spare();

    // I2C initialisieren Wasserstandssensor Haupttank
    init_i2c_waterlevel_main();

    // Init TDS-Sensor
    init_tds_sensor();

    if (xTaskCreate(measure_and_handle_sensor_data_task, "measure_and_handle_sensor_data_task", 8192, NULL, 7, NULL) != pdPASS)
    {
        ESP_LOGE(SENSOR_MAIN_TAG, "task could not be created");
    }
}