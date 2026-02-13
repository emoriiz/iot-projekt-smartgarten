// Author: Lena

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "globals.h"
#include "tds_sensor.h"

// initialisiere alle notwendigen Variablen
int sensor_value = 0;
float tds_value = 0;
float voltage = 0;

/**
 * @brief Initialisiert alle Werte für den TDS-Sensor.
 *
 * Diese Funktion initalisiert alle notwendigen Werte beim Starten des Programms.
 * Genauer gesagt wird der Analog-Digital-Converter konfiguriert.
 *
 */
void init_tds_sensor()
{
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(SENSOR_CHANNEL, ADC_ATTEN_DB_12);
}

/**
 * @brief Misst ppm-Wert.
 *
 * Diese Funktion misst und berechnet den ppm-Wert. Dabei wird ein analoger Wert geholt und in einen digitalen
 * Wert mithilfe des Analog-Digital-Converters umgewandelt. Die Spannungskurve aus dem Datenblatt wird genutzt,
 * um den Wert zu berechnen. Die genaue Formel ist übernommen von der Programmierung des TDS-Sensors für den
 * Arduino. Der berechnete ppm-Wert wird genutzt, um herauszufinden, ob das Wasser genug Nährstoffe enthält.
 * Ansonsten wird eine Warnung per Telegram gesendet, damit manuell Dünger hinzugefügt werden kann.
 *
 */
void measure_tds()
{
    sensor_value = adc1_get_raw(SENSOR_CHANNEL);
    voltage = (sensor_value / 4095.0) * 3.3;                                                                  // 3,3 Volt als Referenzsspannung
    tds_value = (133.42 * voltage * voltage * voltage - 255.86 * voltage * voltage + 857.39 * voltage) * 0.5; // Konvertierung der Spannung zu TDS-Wert (aus der offiziellen Doku, Arduino-Code (https://wiki.seeedstudio.com/Grove-TDS-Sensor/))
    global_sensor_data.water_quality = tds_value + 20;                                                        // Wert angepasst, immer 20 ppm unter tatsächlichem Wert
}
