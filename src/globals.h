// Author: Tim

#ifndef GLOBALS_H
#define GLOBALS_H

#include <stdio.h>
#include <stdbool.h>

#define DEFAULT_DEVIATING_MEASURED_VALUES_NOTIFICATION_INTERVAL 5.0 // Zeit in Minuten

#define DEFAULT_TEMPERATURE_MIN 20.0
#define DEFAULT_TEMPERATURE_MAX 50.0

#define DEFAULT_HUMIDITY_MIN 20.0
#define DEFAULT_HUMIDITY_MAX 70.0

#define DEFAULT_WATERQUALITY_MIN 200.0
#define DEFAULT_WATERQUALITY_MAX 800.0

#define DEFAULT_WATERLEVEL_MAIN_TANK_MIN 3.0
#define DEFAULT_WATERLEVEL_MAIN_TANK_MAX 9.0

#define DEFAULT_WATERLEVEL_SPARE_TANK_MIN 1.0
#define DEFAULT_WATERLEVEL_SPARE_TANK_MAX 9.0

#define DEFAULT_LIGHT_TIME_MIN 9.0
#define DEFAULT_LIGHT_TIME_MAX 21.0
#define DEFAULT_TIME_LIGHT_MANUAL 30.0 // Zeit in Minuten

typedef struct
{
    float deviating_measured_values_notification_interval;

    float temperature_min;
    float temperature_max;

    float humidity_min;
    float humidity_max;

    float waterquality_min;
    float waterquality_max;

    float waterlevel_main_tank_min;
    float waterlevel_main_tank_max;

    float waterlevel_spare_tank_min;
    float waterlevel_spare_tank_max;

    float light_time_min;
    float light_time_max;
    float time_light_manual;

} global_sensor_config_t;

extern global_sensor_config_t global_sensor_config;

typedef struct
{
    float temperature;            // Temperatur in Grad Celsius
    float humidity;               // Luftfeuchtigkeit in %
    float water_quality;          // TDS in ppm
    float water_level_main_tank;  // Wasserstand im Hauptbecken in cm
    float water_level_spare_tank; // Wasserstand im Reservetank in cm
    bool lighting;                // Licht an (true) oder aus (false)
} global_sensor_data_t;

extern global_sensor_data_t global_sensor_data;

#endif
