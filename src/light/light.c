// Author: Nico

#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "light.h"
#include "../telegram/telegram.h"
#include "../rtc/rtc.h"
#include "../../config.h"
#include "../globals.h"

#define GPIO_RELAY_LIGHT GPIO_NUM_33
#define LIGHT_TIME_MIN global_sensor_config.light_time_min
#define LIGHT_TIME_MAX global_sensor_config.light_time_max
#define LIGHT_CHECK_INTERVAL 30000                                       // 30 Sekunden
#define TIME_LIGHT_MANUAL global_sensor_config.time_light_manual * 60000 // Zeit im Minuten (Standard ist 30 Minuten)

typedef enum
{
    LIGHT_AUTO,
    LIGHT_MANUAL_ON,
    LIGHT_MANUAL_OFF
} light_state_t;

static light_state_t light_state = LIGHT_AUTO;
static TaskHandle_t light_task_handle = NULL;
static TimerHandle_t light_timer_handle = NULL;
static uint8_t rtc_time[3];
static const char *TAG = "Light service";

/**
 * @brief Callback-Funktion für den Licht-Timer.
 *
 * Diese Funktion wird aufgerufen, wenn der Licht-Timer abläuft. Sie setzt den
 * Lichtzustand auf automatisch, sendet eine Telegram-Nachricht und benachrichtigt
 * den Licht-Task, falls dieser existiert.
 *
 * @param xTimer Handle des abgelaufenen Timers.
 */
static void light_timer_callback(TimerHandle_t xTimer)
{
    light_state = LIGHT_AUTO;
    send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "The light is controlled automatically again");

    if (light_task_handle != NULL)
    {
        xTaskNotifyGive(light_task_handle);
    }

    light_timer_handle = NULL;
}

/**
 * @brief Task zur Steuerung des Lichts basierend auf der aktuellen Uhrzeit und Sensordaten.
 *
 * Diese Funktion setzt die GPIO-Richtung für das Lichtrelais und steuert das Licht
 * automatisch oder manuell basierend auf dem aktuellen Zustand und den Sensordaten.
 *
 * - Im automatischen Modus wird das Licht basierend auf der Uhrzeit und den Sensordaten ein- oder ausgeschaltet.
 * - Im manuellen Modus kann das Licht unabhängig von der Uhrzeit ein- oder ausgeschaltet werden.
 */
static void light_task()
{
    gpio_set_direction(GPIO_RELAY_LIGHT, GPIO_MODE_OUTPUT);

    while (true)
    {
        rtc_get_time_uint8(rtc_time);

        if (light_state == LIGHT_AUTO)
        {
            if (!global_sensor_data.lighting && rtc_time[0] >= LIGHT_TIME_MIN && rtc_time[0] < LIGHT_TIME_MAX)
            {
                gpio_set_level(GPIO_RELAY_LIGHT, 1);
                global_sensor_data.lighting = true;
                ESP_LOGI(TAG, "Light turned on automatically");
            }
            else if (global_sensor_data.lighting && (rtc_time[0] < LIGHT_TIME_MIN || rtc_time[0] >= LIGHT_TIME_MAX))
            {
                gpio_set_level(GPIO_RELAY_LIGHT, 0);
                global_sensor_data.lighting = false;
                ESP_LOGI(TAG, "Light turned off automatically");
            }
        }
        else if (light_state == LIGHT_MANUAL_ON)
        {
            gpio_set_level(GPIO_RELAY_LIGHT, 1);
            global_sensor_data.lighting = true;
        }
        else if (light_state == LIGHT_MANUAL_OFF)
        {
            gpio_set_level(GPIO_RELAY_LIGHT, 0);
            global_sensor_data.lighting = false;
        }

        // Warte auf nächstes Intervall oder Notification für sofortige Änderung
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LIGHT_CHECK_INTERVAL));
    }
}

/**
 * @brief Schaltet das Licht manuell ein und sendet eine Benachrichtigung über Telegram.
 *
 * Diese Funktion setzt den Lichtzustand auf manuell eingeschaltet, sendet eine Nachricht
 * über Telegram und startet den Licht-Timer, falls dieser nicht bereits läuft.
 */
void set_light_manual_on()
{
    light_state = LIGHT_MANUAL_ON;
    send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Light switched on manually");

    if (light_task_handle != NULL)
    {
        xTaskNotifyGive(light_task_handle);
    }

    if (light_timer_handle == NULL)
    {
        light_timer_handle = xTimerCreate("LightTimer", pdMS_TO_TICKS(TIME_LIGHT_MANUAL), pdFALSE, NULL, light_timer_callback);
    }

    if (xTimerStart(light_timer_handle, 0) != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to start light timer");
    }
}

/**
 * @brief Schaltet das Licht manuell aus und sendet eine Benachrichtigung.
 *
 * Diese Funktion setzt den Lichtzustand auf manuell ausgeschaltet, sendet eine
 * Telegram-Nachricht an den Haupt-Chat und startet einen Timer, der nach einer
 * bestimmten Zeit eine Callback-Funktion aufruft. Wenn der Timer bereits läuft,
 * wird er neu gestartet.
 */
void set_light_manual_off()
{
    light_state = LIGHT_MANUAL_OFF;
    send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Light switched off manually");

    if (light_task_handle != NULL)
    {
        xTaskNotifyGive(light_task_handle);
    }

    if (light_timer_handle == NULL)
    {
        light_timer_handle = xTimerCreate("LightTimer", pdMS_TO_TICKS(TIME_LIGHT_MANUAL), pdFALSE, NULL, light_timer_callback);
    }

    if (xTimerStart(light_timer_handle, 0) != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to start light timer");
    }
}

/**
 * @brief Setzt den Lichtmodus auf automatisch.
 *
 * Diese Funktion setzt den Lichtzustand auf automatisch und sendet eine
 * Benachrichtigung über Telegram. Falls ein Timer läuft, wird dieser
 * abgebrochen. Falls eine Lichttask aktiv ist, wird diese benachrichtigt.
 */
void set_light_auto()
{
    light_state = LIGHT_AUTO;
    send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "The light is controlled automatically again");

    // Falls der Timer läuft -> abbrechen
    if (light_timer_handle != NULL)
    {
        xTimerStop(light_timer_handle, 0);
    }

    if (light_task_handle != NULL)
    {
        xTaskNotifyGive(light_task_handle);
    }
}

/**
 * @brief Erstellt die Licht-Task.
 *
 * Diese Funktion erstellt eine Task für die Lichtsteuerung und überprüft,
 * ob die Task erfolgreich erstellt wurde. Falls die Erstellung fehlschlägt,
 * wird eine Fehlermeldung im Log ausgegeben.
 */
void create_light_task()
{
    if (xTaskCreate(light_task, "light_task", 4096, NULL, 1, &light_task_handle) != pdPASS)
    {
        ESP_LOGE(TAG, "task could not be created");
    }
}
