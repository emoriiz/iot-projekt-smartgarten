// Author: Lena

#ifndef TDS_SENSOR_H
#define TDS_SENSOR_H

#define SENSOR_CHANNEL ADC1_CHANNEL_0 // GPIO 36 (VP) = ADC1_CHANNEL_0 (analog-zu-digital-Konvertierung)

void init_tds_sensor();
void measure_tds();

#endif