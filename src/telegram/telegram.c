// Author: Nico

#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "cJSON.h"
#include "telegram.h"
#include "../globals.h"
#include "../httpclient/httpclient.h"
#include "../light/light.h"
#include "../../config.h"

#define POLLING_INTERVAL 10 // Zeit in Sekunden

typedef struct
{
    int32_t update_id;
    int64_t chat_id;
    char *message_text;
} telegram_response_data_t;

static telegram_response_data_t telegram_response_data = {-1, -1, NULL};
static const char *TAG = "Telegram service";
static char TELEGRAM_BOT_URL[128];

/**
 * @brief Initialisiert die URL des Telegram-Bots.
 *
 * Diese Funktion setzt die Basis-URL für die Telegram-Bot-API und hängt das
 * Bot-Token an die URL an, um die vollständige API-URL zu erstellen.
 */
void init_telegram_bot_url()
{
    strcpy(TELEGRAM_BOT_URL, "https://api.telegram.org/bot");
    strcat(TELEGRAM_BOT_URL, TELEGRAM_BOT_TOKEN);
}

/**
 * @brief Sendet eine Nachricht an einen Telegram-Chat.
 *
 * Diese Funktion formatiert die gegebene Nachricht so, dass sie in einer URL verwendet werden kann,
 * und sendet sie dann an den angegebenen Telegram-Chat.
 *
 * @param chat_id Die ID des Telegram-Chats, an den die Nachricht gesendet werden soll.
 * @param message Die Nachricht, die gesendet werden soll. Leerzeichen und Zeilenumbrüche werden in URL-kodierte Zeichen umgewandelt.
 */
void send_telegram_message(int64_t chat_id, char message[])
{
    char url[512];
    char buffer[16];

    char message_url_ready[512] = "";
    int counter = 0;

    for (int i = 0; i < strlen(message); i++)
    {
        if (message[i] == ' ')
        {
            message_url_ready[counter++] = '%';
            message_url_ready[counter++] = '2';
            message_url_ready[counter++] = '0';
        }
        else if (message[i] == '\n')
        {
            message_url_ready[counter++] = '%';
            message_url_ready[counter++] = '0';
            message_url_ready[counter++] = 'A';
        }
        else
        {
            message_url_ready[counter++] = message[i];
        }
    }

    strcpy(url, TELEGRAM_BOT_URL);
    strcat(url, "/sendMessage?chat_id=");
    snprintf(buffer, sizeof(buffer), "%lld", chat_id);
    strcat(url, buffer);
    strcat(url, "&text=");
    strcat(url, message_url_ready);

    connect_http_client(url, TELEGRAM);
}

/**
 * @brief Sendet den aktuellen Status des Smartgartens über Telegram.
 *
 * Diese Funktion erstellt eine Nachricht mit den aktuellen Sensordaten
 * (Temperatur, Luftfeuchtigkeit, Wasserqualität, Wasserstand im Haupt- und
 * Ersatzbehälter sowie Beleuchtungsstatus) und sendet diese an den Haupt-Chat
 * von Telegram.
 *
 * Die Nachricht enthält die folgenden Informationen:
 * - Temperatur in Grad Celsius
 * - Luftfeuchtigkeit in Prozent
 * - Wasserqualität in ppm
 * - Wasserstand im Hauptbehälter in cm
 * - Wasserstand im Ersatzbehälter in cm
 * - Beleuchtungsstatus (ein/aus)
 */
void send_status_telegram()
{
    char message[512] = "";
    char buffer[10];

    strcat(message, "Status %F0%9F%8C%B1:\n");
    strcat(message, "%F0%9F%8C%A1%EF%B8%8F Temperature: ");
    snprintf(buffer, sizeof(buffer), "%.2f", global_sensor_data.temperature);
    strcat(message, buffer);
    strcat(message, " %C2%B0C\n%F0%9F%92%A6 Humidity: ");
    snprintf(buffer, sizeof(buffer), "%.2f", global_sensor_data.humidity);
    strcat(message, buffer);
    strcat(message, " %\n%F0%9F%92%A7 Fertilization: ");
    snprintf(buffer, sizeof(buffer), "%.2f", global_sensor_data.water_quality);
    strcat(message, buffer);
    strcat(message, " ppm\n%F0%9F%9A%B0 Waterlevel Main Tank: ");
    snprintf(buffer, sizeof(buffer), "%.2f", global_sensor_data.water_level_main_tank);
    strcat(message, buffer);
    strcat(message, " cm\n%F0%9F%AA%A3 Waterlevel Spare Tank: ");
    snprintf(buffer, sizeof(buffer), "%.2f", global_sensor_data.water_level_spare_tank);
    strcat(message, buffer);
    strcat(message, " cm\n%F0%9F%92%A1 Lighting: ");
    strcat(message, global_sensor_data.lighting ? "on" : "off");

    send_telegram_message(TELEGRAM_MAIN_CHAT_ID, message);
}

/**
 * @brief Behandelt eingehende Telegram-Nachrichten und führt entsprechende Aktionen aus.
 *
 * Diese Funktion überprüft die empfangene Nachricht und führt basierend auf dem Inhalt
 * verschiedene Aktionen aus. Unterstützte Befehle sind:
 * - /status: Abfragen der Sensorwerte
 * - /on: Manuelles Einschalten der Beleuchtung
 * - /off: Manuelles Ausschalten der Beleuchtung
 * - /auto: Automatisches Steuern der Beleuchtung
 *
 * Wenn die Nachricht von einem nicht autorisierten Chat stammt, wird eine entsprechende
 * Antwort gesendet und die Nachricht ignoriert.
 *
 * @note Diese Funktion erhöht die update_id nach der Verarbeitung jeder Nachricht.
 */
static void handle_telegram_message()
{
    if (telegram_response_data.chat_id != TELEGRAM_MAIN_CHAT_ID)
    {
        send_telegram_message(telegram_response_data.chat_id, "I can't tell you my status in this chat.");
        (telegram_response_data.update_id)++;
        return;
    }

    if (strcmp(telegram_response_data.message_text, "/status") == 0)
    {
        send_status_telegram();
    }
    else if (strcmp(telegram_response_data.message_text, "/on") == 0)
    {
        set_light_manual_on();
    }
    else if (strcmp(telegram_response_data.message_text, "/off") == 0)
    {
        set_light_manual_off();
    }
    else if (strcmp(telegram_response_data.message_text, "/auto") == 0)
    {
        set_light_auto();
    }
    else
    {
        send_telegram_message(telegram_response_data.chat_id, "I know the following commands:\n- /status: Query sensor values\n- /on: Switch lighting on manually\n- /off: Switch lighting off manually\n- /auto: Automatic lighting control");
    }

    (telegram_response_data.update_id)++;
}

/**
 * @brief Holt die neuesten Updates vom Telegram-Bot.
 *
 * Diese Funktion baut die URL für die Telegram-Bot-API auf, um die neuesten
 * Updates abzurufen. Wenn keine vorherigen Updates vorhanden sind, wird die
 * URL ohne Offset-Parameter erstellt. Andernfalls wird der Offset-Parameter
 * hinzugefügt, um nur neue Updates abzurufen. Die fertige URL wird dann an
 * die HTTP-Client-Verbindung übergeben.
 */
static void telegram_bot_get_updates()
{
    char url[128];
    char buffer[12];

    if (telegram_response_data.update_id == -1)
    {
        strcpy(url, TELEGRAM_BOT_URL);
        strcat(url, "/getUpdates?limit=1");
        connect_http_client(url, TELEGRAM);
    }
    else
    {
        strcpy(url, TELEGRAM_BOT_URL);
        strcat(url, "/getUpdates?limit=1&offset=");
        snprintf(buffer, sizeof(buffer), "%ld", telegram_response_data.update_id);
        strcat(url, buffer);
        connect_http_client(url, TELEGRAM);
    }
}

/**
 * @brief Parst einen JSON-String und verarbeitet Telegram-Nachrichten.
 *
 * Diese Funktion analysiert den übergebenen JSON-String, um Telegram-Nachrichten
 * zu verarbeiten. Der JSON-String kann entweder eine Benutzer- oder Bot-Nachricht
 * enthalten. Die Funktion überprüft den Status der Antwort, extrahiert relevante
 * Informationen und ruft bei Bedarf die Funktion `handle_telegram_message` auf.
 *
 * @param json_string Der zu parsende JSON-String.
 *
 * Aufbau des JSON-Strings bzw. der abgerufenen Daten (bei User Nachricht):
 *     - ok (bool)
 *     - result (array)
 *         - update_id (int)
 *         - message (object)
 *             - text (string)
 *         - chat (object)
 *             - id (int signed)
 *
 * Aufbau des JSON-Strings bzw. der abgerufenen Daten (bei Bot Nachricht):
 *     - ok (bool)
 *     - result (object)
 *         - from (object)
 *             - id (int signed)
 *
 * Die Funktion gibt Fehlermeldungen aus, wenn der JSON-String nicht den erwarteten
 * Aufbau hat oder erforderliche Felder fehlen.
 */
void parse_json_get_values_trigger_telegram_handler(const char *json_string)
{
    bool chat_id_is_valid = false;

    // Parse den JSON-String
    cJSON *root = cJSON_Parse(json_string);
    if (root == NULL)
    {
        ESP_LOGE(TAG, "Error while parsing the JSON string");
        return;
    }

    // Prüfe ob die Antwort von Telegram "ok": true ist
    cJSON *status = cJSON_GetObjectItemCaseSensitive(root, "ok");
    if (status != NULL && cJSON_IsBool(status))
    {
        // cJSON_IsTrue prüft, ob der boolesche Wert "true" ist
        if (cJSON_IsTrue(status))
        {
            ESP_LOGI(TAG, "Status: OK is true");
        }
        else
        {
            ESP_LOGI(TAG, "Status: OK is false");
            cJSON_Delete(root);
            return;
        }
    }
    else
    {
        ESP_LOGE(TAG, "Key 'ok' not found or not a bool");
    }

    // Zugriff auf das "result"-Array
    cJSON *result = cJSON_GetObjectItemCaseSensitive(root, "result");

    // Wenn User schreibt ist result ein Array, wenn Bot schreibt ist Result ein Objekt
    if (cJSON_IsArray(result))
    {
        // Prüfen, ob das Array leer ist
        if (cJSON_GetArraySize(result) == 0)
        {
            ESP_LOGI(TAG, "No new Telegram messages");
            cJSON_Delete(root);
            return;
        }

        // Zugriff auf das erste Objekt im "result"-Array
        cJSON *first_item = cJSON_GetArrayItem(result, 0);
        if (first_item == NULL || !cJSON_IsObject(first_item))
        {
            ESP_LOGI(TAG, "No new Telegram messages or first item in 'result' not found or not an object");
            cJSON_Delete(root);
            return;
        }

        // Zugriff auf den update_id
        cJSON *local_update_id = cJSON_GetObjectItemCaseSensitive(first_item, "update_id");
        if (local_update_id != NULL && cJSON_IsNumber(local_update_id))
        {
            telegram_response_data.update_id = (int32_t)local_update_id->valuedouble;
            ESP_LOGI(TAG, "Received message, update_id: %ld", telegram_response_data.update_id);
        }
        else
        {
            ESP_LOGE(TAG, "update_id not found or not a number");
        }

        // Zugriff auf das "message"-Objekt
        cJSON *message = cJSON_GetObjectItemCaseSensitive(first_item, "message");
        if (message == NULL || !cJSON_IsObject(message))
        {
            ESP_LOGE(TAG, "message object not found or not an object");
            cJSON_Delete(root);
            return;
        }

        // Zugriff auf das "chat"-Objekt
        cJSON *chat = cJSON_GetObjectItemCaseSensitive(message, "chat");
        if (chat == NULL || !cJSON_IsObject(chat))
        {
            ESP_LOGE(TAG, "chat object not found or not an object");
            cJSON_Delete(root);
            return;
        }

        // Zugriff auf chat_id
        cJSON *chat_id = cJSON_GetObjectItemCaseSensitive(chat, "id");
        if (chat_id != NULL && cJSON_IsNumber(chat_id))
        {
            telegram_response_data.chat_id = (int64_t)chat_id->valuedouble;
            ESP_LOGI(TAG, "Received message from chat ID: %lld", telegram_response_data.chat_id);
            chat_id_is_valid = true;
        }
        else
        {
            ESP_LOGE(TAG, "chat_id not found or not a number");
        }

        // Zugriff auf den "text"-String
        cJSON *text = cJSON_GetObjectItemCaseSensitive(message, "text");
        if (text != NULL && cJSON_IsString(text))
        {
            telegram_response_data.message_text = text->valuestring;
            ESP_LOGI(TAG, "Received message: %s", telegram_response_data.message_text);
            if (chat_id_is_valid)
            {
                handle_telegram_message();
            }
        }
        else
        {
            ESP_LOGE(TAG, "text not found or not a string");
        }
    }
    else if (cJSON_IsObject(result))
    {
        // Zugriff auf das "from"-Objekt
        cJSON *from = cJSON_GetObjectItemCaseSensitive(result, "from");
        if (from == NULL || !cJSON_IsObject(from))
        {
            ESP_LOGE(TAG, "from object not found or not an object");
            cJSON_Delete(root);
            return;
        }

        // Zugriff auf id (ist hier die Bot ID)
        cJSON *id = cJSON_GetObjectItemCaseSensitive(from, "id");
        if (id != NULL && cJSON_IsNumber(id))
        {
            if ((int64_t)id->valuedouble == TELEGRAM_BOT_ID)
            {
                // Nachricht kommt vom Bot selbst und soll ignoriert werden
                ESP_LOGI(TAG, "Message from bot itself -> will be ignored");
                cJSON_Delete(root);
                return;
            }
            else
            {
                ESP_LOGI(TAG, "unknown request from: %lld", (int64_t)id->valuedouble);
            }
        }
        else
        {
            ESP_LOGE(TAG, "id of bot not found or not a number");
        }
    }
    else
    {
        ESP_LOGE(TAG, "Key result not found or not an Array or an Object");
        cJSON_Delete(root);
        return;
    }

    // Speicher freigeben
    cJSON_Delete(root);
}

/**
 * @brief Task für das Abfragen von Telegram-Updates.
 *
 * Diese Funktion führt eine Endlosschleife aus, in der sie regelmäßig
 * nach neuen Updates vom Telegram-Bot sucht. Nach jedem Abfragen wird
 * eine Verzögerung eingefügt, um die Abfrageintervalle zu steuern.
 *
 * @note Die Verzögerung wird durch den Wert von POLLING_INTERVAL in Sekunden bestimmt.
 */
static void telegram_polling_task()
{
    while (true)
    {
        telegram_bot_get_updates();
        vTaskDelay(pdMS_TO_TICKS(POLLING_INTERVAL * 1000));
    }
}

/**
 * @brief Erstellt eine Task für das Telegram-Polling.
 *
 * Diese Funktion erstellt eine Task, die für das Polling von Telegram-Nachrichten zuständig ist.
 * Wenn die Task nicht erstellt werden kann, wird eine Fehlermeldung im Log ausgegeben.
 */
void create_telegram_polling_task()
{
    if (xTaskCreate(telegram_polling_task, "telegram_polling_task", 7168, NULL, 2, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "task could not be created");
    }
}