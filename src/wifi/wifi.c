// Author: Tim

#include <stdio.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "../../config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#define ESP_MAXIMUM_RETRY 10
#define WIFI_CHECK_INTERVAL 60000 // 60 Sekunden

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

static EventGroupHandle_t s_wifi_event_group;
static int s_retry_num = 0;
static const char *TAG = "wifi station";

/**
 * @brief Event-Handler für WiFi-Ereignisse.
 *
 * Diese Funktion behandelt verschiedene WiFi-Ereignisse wie Verbindungsaufbau,
 * Verbindungsverlust und IP-Zuweisung.
 *
 * @param arg Benutzerdefinierte Argumente (nicht verwendet).
 * @param event_base Basis des Ereignisses (z.B. WIFI_EVENT oder IP_EVENT).
 * @param event_id ID des Ereignisses (z.B. WIFI_EVENT_STA_START).
 * @param event_data Daten des Ereignisses (abhängig vom Ereignis).
 */
static void event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
        ESP_LOGI(TAG, "Tried to connect first time");
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        if (s_retry_num < ESP_MAXIMUM_RETRY)
        {
            s_retry_num++;
            ESP_LOGI(TAG, "Retrying to connect, attempt %d", s_retry_num);
            esp_wifi_connect();
        }
        else
        {
            ESP_LOGI(TAG, "Max retries reached. Couldnt connect to WiFi. Retrying in 60 secounds");
            s_retry_num = 0;
        }
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        xEventGroupClearBits(s_wifi_event_group, WIFI_FAIL_BIT);
    }
}

/**
 * @brief Initialisiert den WiFi-Station-Modus.
 *
 * Diese Funktion initialisiert den WiFi-Station-Modus, registriert die
 * entsprechenden Event-Handler und startet die WiFi-Verbindung.
 */
void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL, &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL, &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = ESP_WIFI_SSID,
            .password = ESP_WIFI_PASS,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_sta finished.");
}

/**
 * @brief Überprüft periodisch die WLAN-Verbindung und versucht, sie bei Bedarf wiederherzustellen.
 *
 * Diese Funktion wird als Taskausgeführt und überprüft periodisch,
 * ob eine WLAN-Verbindung besteht. Wenn keine Verbindung besteht, wird versucht,
 * die Verbindung wiederherzustellen, indem das Wlan gestoppt und neu gestartet wird.
 *
 * @param pvParameters Parameter für den Task (nicht verwendet).
 */
void wifi_check_task(void *pvParameters)
{
    while (true)
    {
        EventBits_t bits = xEventGroupGetBits(s_wifi_event_group);
        if (!(bits & WIFI_CONNECTED_BIT))
        {
            ESP_LOGI(TAG, "WiFi not connected, trying to reconnect...");
            esp_wifi_stop();
            vTaskDelay(pdMS_TO_TICKS(1000)); // Kurze Pause vor Neustart
            esp_wifi_start();
        }
        vTaskDelay(pdMS_TO_TICKS(WIFI_CHECK_INTERVAL));
    }
}

/**
 * @brief Startet den Task zur Überprüfung der WLAN-Verbindung.
 *
 * Diese Funktion erstellt und startet die-Task, die die WLAN-Verbindung
 * periodisch überprüft und bei Bedarf wiederherstellt.
 */
void start_wifi_check_task()
{
    if (xTaskCreate(wifi_check_task, "wifi_check_task", 4096, NULL, 4, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "task could not be created");
    }
}
