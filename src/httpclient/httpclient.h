// Author: Tim

#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

// Füge einen neuen enum-Wert hinzu, wenn ein neuer HTTPhandler erstellt werden soll
enum HTTPHANDLER
{
    TELEGRAM,
    RTC
};

void connect_http_client(char url[], int httphandler);

#endif