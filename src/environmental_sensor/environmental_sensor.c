// Author: Nico

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "../../lib/bme680-esp-idf-master/components/bme680/bme680.h"
#include "../globals.h"
#include "environmental_sensor.h"
#include "driver/i2c.h"

#define I2C_BUS I2C_NUM_0
#define I2C_SCL_PIN GPIO_NUM_22
#define I2C_SDA_PIN GPIO_NUM_21
#define I2C_FREQ I2C_FREQ_100K

static const char *TAG = "Environmental sensor";
static bme680_sensor_t *bme680_sensor = 0;

/**
 * @brief Misst die Temperatur und Luftfeuchtigkeit mit dem BME680 Sensor.
 *
 * Diese Funktion startet einen Messzyklus des BME680 Sensors, wartet auf die
 * Fertigstellung der Messung und liest anschließend die Temperatur- und
 * Luftfeuchtigkeitswerte aus. Die Werte werden auf zwei Nachkommastellen
 * gerundet und in der globalen Struktur `global_sensor_data` gespeichert.
 *
 * @note Diese Funktion verwendet FreeRTOS vTaskDelay, um auf die Fertigstellung
 *       der Messung zu warten.
 */
void measure_temperature_and_humidity()
{
    bme680_values_float_t values;

    // Ermittelt die Zeit (duration), die der Sensor benötigt, um eine Messung durchzuführen
    uint32_t duration = bme680_get_measurement_duration(bme680_sensor);

    // Trigger Sensor um Messzyklus zu starten
    if (bme680_force_measurement(bme680_sensor))
    {
        // Warte bis die Messwerte verfügbar sind
        vTaskDelay(duration);

        // Lese Sensorwerte
        if (bme680_get_results_float(bme680_sensor, &values))
        {
            // Darstellung mit zwei Nachkommastellen
            global_sensor_data.temperature = (int)(values.temperature * 100) / 100.0;
            global_sensor_data.humidity = (int)(values.humidity * 100) / 100.0;
        }
        else
        {
            ESP_LOGE(TAG, "Error when reading the sensor values");
        }
    }
    else
    {
        ESP_LOGE(TAG, "Error when starting the measuring cycle");
    }
}

/**
 * @brief Initialisiert den BME680 Umweltsensor.
 *
 * Diese Funktion initialisiert die I2C-Schnittstelle und den BME680 Sensor
 * mit der Speicheradresse 1 am I2C Bus. Die Oversampling-Raten werden auf
 * 4x Oversampling für Temperatur und Luftfeuchtigkeit gesetzt, während die
 * Druckmessung übersprungen wird.
 *
 * @return true, wenn die Initialisierung erfolgreich war, andernfalls false.
 */
bool init_environmental_sensor()
{
    // I2C initialisieren
    i2c_init(I2C_BUS, I2C_SCL_PIN, I2C_SDA_PIN, I2C_FREQ);

    // Inizialisiere den Sensor mit Speicheradresse 1 am I2C Bus
    bme680_sensor = bme680_init_sensor(I2C_BUS, BME680_I2C_ADDRESS_1, 0);

    if (bme680_sensor)
    {
        // Ändert die Oversampling-Raten auf 4x Oversampling für Temperatur und Luftfeuchtigkeit. Die Druckmessung wird übersprungen.
        bme680_set_oversampling_rates(bme680_sensor, osr_4x, osr_none, osr_4x);
        return true;
    }
    else
    {
        return false;
    }
}
