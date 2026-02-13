// Author: Nico

#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "pump.h"
#include "../waterlevel_sensor_main_tank/waterlevel_sensor_main_tank.h"
#include "../waterlevel_sensor_spare_tank/waterlevel_sensor_spare_tank.h"
#include "../globals.h"
#include "../telegram/telegram.h"
#include "../../config.h"

#define GPIO_RELAY_PUMP GPIO_NUM_32

static const char *TAG = "Pump service";

/**
 * @brief Füllt den Haupttank auf, wenn der Wasserstand unter dem Minimum liegt und der Ersatztank genügend Wasser hat.
 *
 * Diese Funktion prüft den Wasserstand des Haupttanks und des Ersatztanks. Wenn der Wasserstand des Haupttanks unter
 * dem definierten Minimum liegt und der Wasserstand des Ersatztanks über dem definierten Minimum liegt, wird die Pumpe
 * aktiviert, um den Haupttank aufzufüllen. Die Pumpe bleibt aktiv, bis der Wasserstand des Haupttanks das definierte
 * Maximum erreicht hat oder der Wasserstand des Ersatztanks unter das Minimum fällt.
 *
 * Wenn der Wasserstand des Ersatztanks während des Auffüllvorgangs unter das Minimum fällt, wird die Pumpe deaktiviert
 * und der Vorgang abgebrochen. Eine Fehlermeldung wird geloggt und eine Benachrichtigung wird über Telegram gesendet.
 */
void refill_main_tank()
{
    if (global_sensor_data.water_level_main_tank <= global_sensor_config.waterlevel_main_tank_min && global_sensor_data.water_level_spare_tank > global_sensor_config.waterlevel_spare_tank_min)
    {
        gpio_set_level(GPIO_RELAY_PUMP, 1);

        while (global_sensor_data.water_level_main_tank <= global_sensor_config.waterlevel_main_tank_max)
        {
            check_waterlevel_main_tank();
            check_waterlevel_spare_tank();

            if (global_sensor_data.water_level_spare_tank <= global_sensor_config.waterlevel_spare_tank_min)
            {
                gpio_set_level(GPIO_RELAY_PUMP, 0);
                ESP_LOGE(TAG, "Refill main tank cancelled, waterlevel spare tank is too low");
                send_telegram_message(TELEGRAM_MAIN_CHAT_ID, "Refill main tank cancelled, waterlevel spare tank is too low");
                return;
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
        gpio_set_level(GPIO_RELAY_PUMP, 0);
    }
}

/**
 * @brief Initialisiert die Pumpe und den Taster.
 *
 * Diese Funktion setzt die GPIO-Richtung für das Pumpenrelais auf Ausgang
 * und den Pegel auf 0 (ausgeschaltet). Außerdem wird die GPIO-Richtung
 * für den Taster auf Eingang gesetzt.
 */
void init_pump()
{
    gpio_set_direction(GPIO_RELAY_PUMP, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_RELAY_PUMP, 0);
}
