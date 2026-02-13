// Author: Tim

#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_tls.h"
#include "esp_crt_bundle.h"
#include "esp_http_server.h"
#include "cJSON.h"

// komprimierte html-Header-Dateien
#include "./html/home_html_gz.h"
#include "./html/config_html_gz.h"
#include "./html/history_html_gz.h"

#include "../globals.h"
#include "../data-logging/sd-card.h"
#include "../rtc/rtc.h"

#define MAX_BUF_SIZE 520

static const char *TAG = "webserver";

// Im Folgenden sind die verschiedenen Handler definiert, die aufgerufen werden können.

/**
 * @brief Liest den Request-Body aus und speichert ihn in einem Buffer
 *
 * @param req Request-Objekt
 * @param buf Buffer, in dem der Request-Body gespeichert wird
 * @return esp_err_t ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t get_req_body(httpd_req_t *req, char *buf)
{
    int total_len = req->content_len;
    // Auslesen des gesamten Request-Bodys
    if (total_len > MAX_BUF_SIZE)
    {
        ESP_LOGE(TAG, "Request body is too big.");
        return ESP_FAIL;
    }
    if (total_len <= 0)
    {
        ESP_LOGE(TAG, "Request body is empty.");
        return ESP_FAIL;
    }
    else
    {
        int read_len = httpd_req_recv(req, buf, MAX_BUF_SIZE);
        if (read_len <= 0)
        {
            ESP_LOGE(TAG, "Failed to read from request body.");
            return ESP_FAIL;
        }
        buf[read_len] = '\0';
        ESP_LOGI(TAG, "Reqcontent: %s", buf);
        return ESP_OK;
    }
}

/**
 * @brief Ändert die Konfigurationseinstellungen
 *
 * @param json_body JSON-Objekt mit den neuen Konfigurationseinstellungen
 * @return esp_err_t    ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t change_config(cJSON *json_body)
{
    if (json_body == NULL)
    {
        ESP_LOGI(TAG, "Couldnt read JSONbody");
        return ESP_FAIL;
    }
    cJSON *json_temp_min = cJSON_GetObjectItemCaseSensitive(json_body, "temperature_min");
    cJSON *json_temp_max = cJSON_GetObjectItemCaseSensitive(json_body, "temperature_max");
    cJSON *json_humidtiy_min = cJSON_GetObjectItemCaseSensitive(json_body, "humidity_min");
    cJSON *json_humidity_max = cJSON_GetObjectItemCaseSensitive(json_body, "humidity_max");
    cJSON *json_waterquality_min = cJSON_GetObjectItemCaseSensitive(json_body, "waterquality_min");
    cJSON *json_waterquality_max = cJSON_GetObjectItemCaseSensitive(json_body, "waterquality_max");
    cJSON *json_waterlevel_main_tank_min = cJSON_GetObjectItemCaseSensitive(json_body, "waterlevel_main_tank_min");
    cJSON *json_waterlevel_main_tank_max = cJSON_GetObjectItemCaseSensitive(json_body, "waterlevel_main_tank_max");
    cJSON *json_light_time_min = cJSON_GetObjectItemCaseSensitive(json_body, "light_time_min");
    cJSON *json_light_time_max = cJSON_GetObjectItemCaseSensitive(json_body, "light_time_max");
    cJSON *json_light_manual = cJSON_GetObjectItemCaseSensitive(json_body, "light_manual");

    global_sensor_config.temperature_min = (float)json_temp_min->valuedouble;
    global_sensor_config.temperature_max = (float)json_temp_max->valuedouble;
    global_sensor_config.humidity_min = (float)json_humidtiy_min->valuedouble;
    global_sensor_config.humidity_max = (float)json_humidity_max->valuedouble;
    global_sensor_config.waterquality_min = (float)json_waterquality_min->valuedouble;
    global_sensor_config.waterquality_max = (float)json_waterquality_max->valuedouble;
    global_sensor_config.waterlevel_main_tank_min = (float)json_waterlevel_main_tank_min->valuedouble;
    global_sensor_config.waterlevel_main_tank_max = (float)json_waterlevel_main_tank_max->valuedouble;
    global_sensor_config.light_time_min = (float)json_light_time_min->valuedouble;
    global_sensor_config.light_time_max = (float)json_light_time_max->valuedouble;
    global_sensor_config.time_light_manual = (float)json_light_manual->valuedouble;

    ESP_LOGI(TAG, "Config changed");
    return ESP_OK;
}

/**
 * @brief Handler für die Root-URL
 *
 * @param req Request-Objekt
 * @return esp_err_t    ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t get_root_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");

    httpd_resp_send(req, (const char *)home_html_gz, home_html_gz_len);
    ESP_LOGI(TAG, "Root handler called");
    return ESP_OK;
}

/**
 * @brief Handler für die Config-URL
 *
 * @param req Request-Objekt
 * @return esp_err_t ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t get_config_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_send(req, (const char *)config_html_gz, config_html_gz_len);
    ESP_LOGI(TAG, "Get Config handler called");
    return ESP_OK;
}

/**
 * @brief Handler für die History-URL
 *
 * @param req Request-Objekt
 * @return esp_err_t ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t get_history_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Request headers size: %d", req->content_len);
    ESP_LOGI(TAG, "History handler called");
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_send(req, (const char *)history_html_gz, history_html_gz_len);
    return ESP_OK;
}

/**
 * @brief Handler für das Abrufen von Log-Dateien.
 *
 * Diese Funktion wird aufgerufen, wenn eine HTTP-Anfrage zum Abrufen von Log-Dateien empfangen wird.
 * Sie liest die Log-Datei basierend auf dem aktuellen Datum vom SD-Karten-Speicher und sendet den Inhalt
 * als JSON-Antwort zurück.
 *
 * @param req Zeiger auf die HTTP-Anfrage.
 * @return esp_err_t ESP_OK bei Erfolg, ESP_FAIL bei Fehler.
 */
esp_err_t get_logs_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Request headers size: %d", req->content_len);
    ESP_LOGI(TAG, "Get Logs handler called");
    char date_buffer[13];
    rtc_get_date_string(date_buffer);
    char filepath[40];
    snprintf(filepath, sizeof(filepath), "/sdcard/%s.jsonl", date_buffer);
    ESP_LOGI(TAG, "Reading file %s", filepath);
    FILE *file = fopen(filepath, "r");
    if (!file)
    {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Datei nicht gefunden");
        return ESP_FAIL;
    }

    char buffer[512]; // Puffer für das Senden der Datei
    size_t read_bytes;

    // Setze Content-Type auf JSON
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Transfer-Encoding", "chunked");

    // Datei in Blöcken senden
    while ((read_bytes = fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        httpd_resp_send_chunk(req, buffer, read_bytes);
    }

    fclose(file);

    httpd_resp_send_chunk(req, NULL, 0); // Übertragung abschließen

    return ESP_OK;
}

/**
 * @brief Handler für die Data-URL
 *
 * @param req Request-Objekt
 * @return esp_err_t    ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t get_data_handler(httpd_req_t *req)
{
    // Erstelle ein neues JSON-Objekt
    cJSON *json = cJSON_CreateObject();
    if (json == NULL)
    {
        fprintf(stderr, "Fehler beim Erstellen des JSON-Objekts\n");
        return EXIT_FAILURE;
    }

    // Füge die Strukturwerte als JSON-Felder hinzu
    if (cJSON_AddNumberToObject(json, "temperature", global_sensor_data.temperature) == NULL ||
        cJSON_AddNumberToObject(json, "humidity", global_sensor_data.humidity) == NULL ||
        cJSON_AddNumberToObject(json, "water_quality", global_sensor_data.water_quality) == NULL ||
        cJSON_AddNumberToObject(json, "water_level_main_tank", global_sensor_data.water_level_main_tank) == NULL ||
        cJSON_AddNumberToObject(json, "water_level_spare_tank", global_sensor_data.water_level_spare_tank) == NULL ||
        cJSON_AddNumberToObject(json, "light", global_sensor_data.lighting) == NULL)
    {
        fprintf(stderr, "Fehler beim Hinzufügen von Daten zum JSON-Objekt\n");
        cJSON_Delete(json);
        return EXIT_FAILURE;
    }

    // Konvertiere das JSON-Objekt in einen String (formatiert)
    char *jsonString = cJSON_Print(json);
    if (jsonString == NULL)
    {
        fprintf(stderr, "Fehler beim Konvertieren des JSON-Objekts in einen String\n");
        cJSON_Delete(json);
        return EXIT_FAILURE;
    }

    // Gib den erzeugten JSON-String aus
    ESP_LOGI(TAG, "Erzeugtes JSON:\n%s", jsonString);

    httpd_resp_send(req, jsonString, HTTPD_RESP_USE_STRLEN);
    ESP_LOGI(TAG, "GET DATA handler called");
    // Speicher freigeben
    free(jsonString);
    cJSON_Delete(json);
    return ESP_OK;
}

/**
 * @brief Handler für den Post-Request zum Ändern der Konfigurationseinstellungen
 *
 * @param req Request-Objekt
 * @return esp_err_t ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t post_config_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Post Config handler called");
    char buf[MAX_BUF_SIZE];

    if (get_req_body(req, buf) == ESP_OK)
    {
        cJSON *json_body = cJSON_Parse(buf);
        if (change_config(json_body) == ESP_OK)
        {
            ESP_LOGI(TAG, "Config changed succesfully");
            const char resp[] = "Config changed succesfully";
            httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
            return ESP_OK;
        }
    }
    else
    {
        ESP_LOGI(TAG, "Something went wrong changing the config settings");
        const char resp[] = "Something went wrong changing the config settings";
        httpd_resp_set_status(req, "500 Internal Server Error");
        httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    return ESP_FAIL;
}

/**
 * @brief Handler für den Get-Request der Konfigurationseinstellungen
 *
 * @param req Request-Objekt
 * @return esp_err_t    ESP_OK, wenn erfolgreich, sonst ESP_FAIL
 */
esp_err_t get_setting_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Get setting handler called");
    // Erstelle ein neues JSON-Objekt
    cJSON *json = cJSON_CreateObject();
    if (json == NULL)
    {
        fprintf(stderr, "Fehler beim Erstellen des JSON-Objekts\n");
        return ESP_FAIL;
    }

    // Füge die Strukturwerte als JSON-Felder hinzu
    if (cJSON_AddNumberToObject(json, "temperature_min", global_sensor_config.temperature_min) == NULL ||
        cJSON_AddNumberToObject(json, "temperature_max", global_sensor_config.temperature_max) == NULL ||
        cJSON_AddNumberToObject(json, "humidity_min", global_sensor_config.humidity_min) == NULL ||
        cJSON_AddNumberToObject(json, "humidity_max", global_sensor_config.humidity_max) == NULL ||
        cJSON_AddNumberToObject(json, "waterquality_min", global_sensor_config.waterquality_min) == NULL ||
        cJSON_AddNumberToObject(json, "waterquality_max", global_sensor_config.waterquality_max) == NULL ||
        cJSON_AddNumberToObject(json, "waterlevel_main_tank_min", global_sensor_config.waterlevel_main_tank_min) == NULL ||
        cJSON_AddNumberToObject(json, "waterlevel_main_tank_max", global_sensor_config.waterlevel_main_tank_max) == NULL ||
        cJSON_AddNumberToObject(json, "waterlevel_spare_tank_min", global_sensor_config.waterlevel_spare_tank_min) == NULL ||
        cJSON_AddNumberToObject(json, "waterlevel_spare_tank_max", global_sensor_config.waterlevel_spare_tank_max) == NULL ||
        cJSON_AddNumberToObject(json, "light_time_min", global_sensor_config.light_time_min) == NULL ||
        cJSON_AddNumberToObject(json, "light_time_max", global_sensor_config.light_time_max) == NULL ||
        cJSON_AddNumberToObject(json, "light_manual", global_sensor_config.time_light_manual) == NULL)
    {
        fprintf(stderr, "Fehler beim Hinzufügen von Daten zum JSON-Objekt\n");
        cJSON_Delete(json);
        return ESP_FAIL;
    }

    // Konvertiere das JSON-Objekt in einen String (formatiert)
    char *jsonString = cJSON_Print(json);
    if (jsonString == NULL)
    {
        fprintf(stderr, "Fehler beim Konvertieren des JSON-Objekts in einen String\n");
        cJSON_Delete(json);
        return ESP_FAIL;
    }

    // Gib den erzeugten JSON-String aus
    ESP_LOGI(TAG, "Erzeugtes JSON:\n%s", jsonString);

    httpd_resp_send(req, jsonString, HTTPD_RESP_USE_STRLEN);
    // Speicher freigeben
    free(jsonString);
    cJSON_Delete(json);
    return ESP_OK;
}

// Im Folgenden sind die verschieden URI definiert, die aufgerufen werden können.

httpd_uri_t uri_get_root = {
    .uri = "/",
    .method = HTTP_GET,
    .handler = get_root_handler,
    .user_ctx = NULL};

httpd_uri_t uri_get_config = {
    .uri = "/configs",
    .method = HTTP_GET,
    .handler = get_config_handler,
    .user_ctx = NULL};

httpd_uri_t uri_get_history = {
    .uri = "/history",
    .method = HTTP_GET,
    .handler = get_history_handler,
    .user_ctx = NULL};

httpd_uri_t uri_get_logs = {
    .uri = "/logs",
    .method = HTTP_GET,
    .handler = get_logs_handler,
    .user_ctx = NULL};

httpd_uri_t uri_get_data = {
    .uri = "/data",
    .method = HTTP_GET,
    .handler = get_data_handler,
    .user_ctx = NULL};

httpd_uri_t uri_post_config = {
    .uri = "/configs",
    .method = HTTP_POST,
    .handler = post_config_handler,
    .user_ctx = NULL};

httpd_uri_t uri_get_config_setting = {
    .uri = "/configs/config",
    .method = HTTP_GET,
    .handler = get_setting_handler,
    .user_ctx = NULL};

/**
 * @brief Initialisiert den Webserver
 *
 * @return httpd_handle_t Webserver
 */
httpd_handle_t webserver_init()
{
    /* Generate default configuration */
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    /* Empty handle to esp_http_server */
    httpd_handle_t server = NULL;
    /* Start the httpd server */
    if (httpd_start(&server, &config) == ESP_OK)
    {
        /* Register URI handlers */
        httpd_register_uri_handler(server, &uri_get_root);
        httpd_register_uri_handler(server, &uri_get_config);
        httpd_register_uri_handler(server, &uri_get_history);
        httpd_register_uri_handler(server, &uri_get_logs);
        httpd_register_uri_handler(server, &uri_post_config);
        httpd_register_uri_handler(server, &uri_get_data);
        httpd_register_uri_handler(server, &uri_get_config_setting);
    }

    return server;
}

/**
 * @brief Task, der den Webserver laufen lässt
 *
 * @param webserver Webserver
 */
void run_webserver(void *webserver)
{
    httpd_handle_t server = *((httpd_handle_t *)webserver);
    while (server != NULL)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    ESP_LOGI(TAG, "Webserver stopped");
}

/**
 * @brief Erstellt den Task, der den Webserver laufen lässt
 *
 * @param server Handle zum Webserver
 */
void create_webserver_task(httpd_handle_t server)
{
    if (xTaskCreate(run_webserver, "run_webserver", 2048, (void *)&server, 5, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "task could not be created");
    }
}
