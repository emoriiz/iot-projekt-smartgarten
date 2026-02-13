// Author: Lena

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "waterlevel_sensor_main_tank.h"
#include "../globals.h"

// I2C Konfiguration
#define I2C_MASTER_SDA_MAIN GPIO_NUM_21
#define I2C_MASTER_SCL_MAIN GPIO_NUM_22
#define I2C_MASTER_FREQ_HZ_MAIN 100000
#define I2C_MASTER_PORT_MAIN I2C_NUM_0

// I2C Adressen
#define WATERLEVEL_LOW_ADDRESS_MAIN 0x77  // für Daten 1 bis 8 (8 Bytes)
#define WATERLEVEL_HIGH_ADDRESS_MAIN 0x78 // für Daten 9 bis 20 (12 Bytes)

// Sensor Konfiguration
#define CAPACITIVE_SENSOR_VALUE_MIN_MAIN 245
#define CAPACITIVE_SENSOR_VALUE_MAX_MAIN 250

static const char *TAG = "Waterlevel main tank sensor";

static int error_counter = 0;

static uint8_t low_data[8] = {0};
static uint8_t high_data[12] = {0};

static void get_low_8_section_value_main();
static void get_high_12_section_value_main();

/**
 * @brief Initialisiert alle Werte für den Reservertank.
 *
 * Diese Funktion initalisiert alle notwendigen Werte beim Starten des Programms.
 */
void init_i2c_waterlevel_main()
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_MAIN,
        .scl_io_num = I2C_MASTER_SCL_MAIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ_MAIN,
    };

    ESP_ERROR_CHECK(i2c_param_config(I2C_MASTER_PORT_MAIN, &conf));
    // driver install wird hier nicht benötigt, da es beim Umgebungssensor (BME680) in der lib installiert wird
    // ESP_ERROR_CHECK(i2c_driver_install(I2C_MASTER_PORT, conf.mode, 0, 0, 0));
}

/**
 * @brief Liest die Daten der beiden Abschnitte
 *
 * Diese Funktion liest die Daten des unteren und des oberen Abschnitts.
 *
 * Wenn das Datenauslesen ein paar Mal unerwartet gelaufen ist, wird eine Fehlermeldung ausgegeben.
 */
esp_err_t i2c_read_data_main(uint8_t sensor_addr, uint8_t *data, size_t len)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();

    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (sensor_addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, len, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_PORT_MAIN, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK)
    {
        error_counter += 1;
        if (error_counter < 5)
        {
            get_low_8_section_value_main();
            get_high_12_section_value_main();
        }
        else
        {
            ESP_LOGE(TAG, "Errors while reading 0x%02X: %s", sensor_addr, esp_err_to_name(ret));
        }
    }
    error_counter = 0;
    return ret;
}

/**
 * @brief Holt die notwendigen Daten, um die Anzahl an Abschnitten unten (max. 8) zu bekommen, welche im Wasser sind.
 *
 * Diese Funktion holt sich die notwendigen Daten, um die Werte der einzelnen Abschnitte zu bekommen. Die Abschnitte
 * sind im Abstand von je 0,5 cm angeordnet. Da es sich hierbei um die untere Sektion handelt und es hier 8 Abschnitte
 * gibt, geht es von 0,5 cm bis 4 cm.
 *
 * Wenn fünf mal am Stück keine korrekten Daten zurückkamen, wird eine Fehlermeldung ausgegeben.
 */
static void get_low_8_section_value_main()
{
    memset(low_data, 0, sizeof(low_data));
    i2c_read_data_main(WATERLEVEL_LOW_ADDRESS_MAIN, low_data, 8);
}

/**
 * @brief Holt die notwendigen Daten, um die Anzahl an Abschnitten oben (max. 12) zu bekommen, welche im Wasser sind.
 *
 * Diese Funktion holt sich die notwendigen Daten, um die Werte der einzelnen Abschnitte zu bekommen. Die Abschnitte
 * sind im Abstand von je 0,5 cm angeordnet. Da es sich hierbei um die obere Sektion handelt und es hier 12 Abschnitte
 * gibt, geht es von 4,5 cm bis 10 cm.
 *
 * Wenn fünf mal am Stück keine korrekten Daten zurückkamen, wird eine Fehlermeldung ausgegeben.
 */
static void get_high_12_section_value_main()
{
    memset(high_data, 0, sizeof(high_data));
    i2c_read_data_main(WATERLEVEL_HIGH_ADDRESS_MAIN, high_data, 12);
}

/**
 * @brief Berechnet den Wasserstand im Hauptbecken und gibt ihn aus.
 *
 * Diese Funktion holt sich die Anzahl aller Abschnitte, welche mit Wasser bedeckt sind. Dafür wird geschaut, welche
 * Werte zwischen 245 und 250 sind. Diese zählen dann dazu. Die Anzahl wird mit 0,5 multipliziert, um den Wasserstand
 * in cm zu erhalten.
 */
void check_waterlevel_main_tank()
{
    uint8_t low_count = 0;
    uint8_t high_count = 0;
    char low_values_string[128];
    char high_values_string[128];
    char buffer[16];

    // Hole Werte aus dem Speicher des Sensors
    get_low_8_section_value_main();
    get_high_12_section_value_main();

    strcpy(low_values_string, "low 8 sections values: ");

    // Ermittel alle 8 Werte des unteren Abschnitts
    for (int i = 0; i < 8; i++)
    {
        snprintf(buffer, sizeof(buffer), " %d,", low_data[i]);
        strcat(low_values_string, buffer);

        if (low_data[i] >= CAPACITIVE_SENSOR_VALUE_MIN_MAIN && low_data[i] <= CAPACITIVE_SENSOR_VALUE_MAX_MAIN)
        {
            low_count++;
        }
    }

    ESP_LOGI(TAG, "%s", low_values_string);

    strcpy(high_values_string, "high 12 sections values: ");

    // Ermittel alle 12 Werte des oberen Abschnitts
    for (int i = 0; i < 12; i++)
    {
        snprintf(buffer, sizeof(buffer), " %d,", high_data[i]);
        strcat(high_values_string, buffer);

        if (high_data[i] >= CAPACITIVE_SENSOR_VALUE_MIN_MAIN && high_data[i] <= CAPACITIVE_SENSOR_VALUE_MAX_MAIN)
        {
            high_count++;
        }
    }

    ESP_LOGI(TAG, "%s", high_values_string);

    // Errechne Wasserstand in cm
    global_sensor_data.water_level_main_tank = (low_count + high_count) * 0.5;
}