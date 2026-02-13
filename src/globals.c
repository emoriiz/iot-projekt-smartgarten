// Author: Tim

#include "globals.h"

// Hier können Globale Variablen definiert werden, damit sie eine primäre initialisierung haben
global_sensor_config_t global_sensor_config = {
    .deviating_measured_values_notification_interval = DEFAULT_DEVIATING_MEASURED_VALUES_NOTIFICATION_INTERVAL,
    .temperature_min = DEFAULT_TEMPERATURE_MIN,
    .temperature_max = DEFAULT_TEMPERATURE_MAX,
    .humidity_min = DEFAULT_HUMIDITY_MIN,
    .humidity_max = DEFAULT_HUMIDITY_MAX,
    .waterquality_min = DEFAULT_WATERQUALITY_MIN,
    .waterquality_max = DEFAULT_WATERQUALITY_MAX,
    .waterlevel_main_tank_min = DEFAULT_WATERLEVEL_MAIN_TANK_MIN,
    .waterlevel_main_tank_max = DEFAULT_WATERLEVEL_MAIN_TANK_MAX,
    .waterlevel_spare_tank_min = DEFAULT_WATERLEVEL_SPARE_TANK_MIN,
    .waterlevel_spare_tank_max = DEFAULT_WATERLEVEL_SPARE_TANK_MAX,
    .light_time_min = DEFAULT_LIGHT_TIME_MIN,
    .light_time_max = DEFAULT_LIGHT_TIME_MAX,
    .time_light_manual = DEFAULT_TIME_LIGHT_MANUAL};

global_sensor_data_t global_sensor_data = {0.0, 0.0, 0.0, 0.0, 0.0, false};