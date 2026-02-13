// Author: Tim

#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "../globals.h"
#include "../telegram/telegram.h"
#include "httpclient.h"
#include "../rtc/rtc.h"

static const char *HTTP_TAG = "HTTP service";
static const char *HTTP_RTC_TAG = "HTTP RTC service";
static const char *HTTP_TELEGRAM_TAG = "HTTP TELEGRAM service";

/**
 * @brief Verarbeitet die HTTP-Events für den Telegram-Client.
 *
 * Diese Funktion verarbeitet die HTTP-Events für den Telegram-Client.
 *
 * @param evt Das HTTP-Event.
 * @return ESP_OK, wenn die Verarbeitung erfolgreich war, andernfalls ein Fehler.
 */
static esp_err_t http_event_handler_telegram(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
    case HTTP_EVENT_ERROR:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_ERROR");
        break;
    case HTTP_EVENT_ON_CONNECTED:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_ON_CONNECTED");
        break;
    case HTTP_EVENT_HEADER_SENT:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_HEADER_SENT");
        break;
    case HTTP_EVENT_ON_HEADER:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_ON_HEADER");
        printf("%.*s", evt->data_len, (char *)evt->data);
        break;
    case HTTP_EVENT_ON_DATA:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
        parse_json_get_values_trigger_telegram_handler(evt->data);
        break;
    case HTTP_EVENT_ON_FINISH:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_ON_FINISH");
        break;
    case HTTP_EVENT_DISCONNECTED:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_DISCONNECTED");
        break;
    case HTTP_EVENT_REDIRECT:
        ESP_LOGI(HTTP_TELEGRAM_TAG, "HTTP_EVENT_REDIRECT");
        break;
    }
    return ESP_OK;
}

/**
 * @brief Verarbeitet die HTTP-Events für die RTC.
 *
 * Diese Funktion verarbeitet die HTTP-Events für die RTC.
 *
 * @param evt Das HTTP-Event.
 * @return ESP_OK, wenn die Verarbeitung erfolgreich war, andernfalls ein Fehler.
 */
static esp_err_t http_event_handler_rtc(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
    case HTTP_EVENT_ERROR:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_ERROR");
        break;
    case HTTP_EVENT_ON_CONNECTED:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_ON_CONNECTED");
        break;
    case HTTP_EVENT_HEADER_SENT:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_HEADER_SENT");
        break;
    case HTTP_EVENT_ON_HEADER:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_ON_HEADER");
        printf("%.*s", evt->data_len, (char *)evt->data);
        break;
    case HTTP_EVENT_ON_DATA:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
        uint16_t api_data[6];
        rtc_decode_http_request((char *)evt->data, api_data);
        rtc_set_time(api_data);
        break;
    case HTTP_EVENT_ON_FINISH:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_ON_FINISH");
        break;
    case HTTP_EVENT_DISCONNECTED:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_DISCONNECTED");
        break;
    case HTTP_EVENT_REDIRECT:
        ESP_LOGI(HTTP_RTC_TAG, "HTTP_EVENT_REDIRECT");
        break;
    }
    return ESP_OK;
}

/**
 * @brief Verbindet den HTTP-Client mit der gegebenen URL.
 *
 * Diese Funktion verbindet den HTTP-Client mit der gegebenen URL und verwendet
 * den gegebenen Handler, um die HTTP-Events zu verarbeiten.
 *
 * @param url Die URL, mit der der HTTP-Client verbunden werden soll.
 * @param httphandler Der Handler, der die HTTP-Events verarbeitet.
 * @param httphandler 0 = RTC, 1 = TELEGRAM
 */
void connect_http_client(char url[], int httphandler)
{
    esp_http_client_config_t config = {0};
    if (httphandler == TELEGRAM)
    {
        config.url = url;
        config.event_handler = http_event_handler_telegram;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.buffer_size = 2048;
        config.buffer_size_tx = 2048;
    }
    else if (httphandler == RTC)
    {
        config.url = url;
        config.event_handler = http_event_handler_rtc;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.buffer_size = 512;
        config.buffer_size_tx = 512;
    }

    if (config.event_handler == NULL)
    {
        ESP_LOGI(HTTP_TAG, "No fitting eventhandler");
    }
    else
    {
        esp_http_client_handle_t client;
        client = esp_http_client_init(&config);
        esp_err_t err = esp_http_client_perform(client);
        if (err == ESP_OK)
        {
            ESP_LOGI(HTTP_TAG, " Status  =  %d , length = %" PRId64, esp_http_client_get_status_code(client), esp_http_client_get_content_length(client));
        }
        esp_http_client_cleanup(client);
    }
}
