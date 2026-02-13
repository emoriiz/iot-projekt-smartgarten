// Author: Nico

#ifndef TELEGRAM_H
#define TELEGRAM_H

#include <stdio.h>

void init_telegram_bot_url();
void parse_json_get_values_trigger_telegram_handler(const char *json_string);
void create_telegram_polling_task();
void send_telegram_message(int64_t chat_id, char message[]);
void send_status_telegram();

#endif