# IoT Projekt Smartgarten
Dieses Projekt wurde im Rahmen des Moduls Internet of Things (IoT) im Studiengang Angewandte Informatik entwickelt. Der Smartgarten ist ein automatisiertes Hydrokultursystem, bei dem die Wurzeln der Pflanzen direkt im Wasser hängen. Durch die Nutzung verschiedener Sensoren und Aktoren wird eine optimierte Pflanzenpflege ermöglicht.

Für das Projekt wurde ein Wemos Lolin D32 Pro Board mit einem ESP32 Mikrocontroller verwendet. Zusätzlich wurde eine von der Hochschule entwickelte Adapterplatine mit Grove Steckverbindern eingesetzt. Auf dem Mikrocontroller läuft das Betriebssystem FreeRTOS und das Projekt wurde mit dem Espressif IoT Development Framework (ESP-IDF) in C geschrieben. Dafür wurde das PlatformIO Plugin in Visual Studio Code verwendet.

Der Smartgarten misst kontinuierlich Temperatur, Luftfeuchtigkeit, den Wasserstand im Haupt- und Reservebecken sowie die Nährstoffkonzentration (TDS) und steuert automatisch Beleuchtung und Wasserzufuhr. Eine Pumpe sorgt für die optimale Wasserzufuhr in Anhängigkeit der Wasserstände, während ein Webserver und eine Weboberfläche die Steuerung und Überwachung aus der Ferne (im gleichen Netzwerk) ermöglichen. Zusätzlich werden alle Messwerte gespeichert und können über die Webseite eingesehen werden, während kritische Werte und Nachrichten direkt per Telegram gemeldet werden. Eine RTC sorgt für die eine korrekte Systemuhrzeit.

Anleitungen zu den Komponeneten sind weiter unten verlinkt.

## Bilder zum Projekt
### Hydrokultur
![Hydrokultur](/assets/hydrokultur.png)
### Webseite Home Seite
![Webseite Home](/assets/website_home.png)
### Webseite History Seite
![Webseite History](/assets/website_history.png)
### Webseite Config Seite
![Webseite Config](/assets/website_config.png)
### Telegram Funktionen
![Telegram Befehle](/assets/telegram_commands.jpg)
![Telegram Steuerung](/assets/telegram_control.jpg)
![Telegram Benachrichtigungen](/assets/telegram_messages.jpg)
![Telegram Status](/assets/telegram_status.jpg)


## Struktur und Verantwortlichkeiten des Quellcodes

### Struktur des Projekts
Auf oberster Ebende des Projekts befinden sich die Datei ``custom_partition.csv``. Diese erstellt eine Partitionstabelle für den Speicher des Mikrocontrollers um genügend Speicherplatz für den Quellcode zu haben. Die Partitionstabelle wird in der ``platformio.ini`` Datei dem Projekt hinzugefügt.

Im Ordner ``assets`` sind die drawio Zeichnung und das Bild zu den unten aufgeführten Anschlüssen zu finden.

Im Ordner ``lib`` ist der Quellcode einer [Library von GitHub](https://github.com/gschorcht/bme680-esp-idf) eingebunden, diese wird für den Umgebungssensor BME680 benötigt.

Im Ordner ``src`` befinden sich unter andem Unterordner zu jedem Modul des Projekts, welche wiederum eine ``.c`` und ``.h`` Datei enthalten. In der ``.c`` Datei ist jeweils die Logik des Moduls zu finden und in den ``.h`` Dateien werden Funktionen der Module nach außen gegeben, sodass sie von deren Modulen oder im Hauptprogramm aufgerufen werden können. Außerdem befinden sich im ``src`` Ordern die Dateien ``globals.h`` in der globale Variablen deklariert und ``globals.c`` in der sie initialisiert werden. Die Datei ``main.c`` ist die Hauptdatei des Projekts, von dieser aus werden die entsrechenden Tasks erstellt und Funktionen aufgerufen.

### Module, Sensoren und Aktoren
| Modul | GPIO-Pin | Verantwortliche Person | Sensor / Aktor |
| :---: | :---: | :---: | :---: |
| WIFI | -- | Tim | -- |
| Webserver | -- | Tim | -- |
| Data Logging (SD-Card) | 4, 18, 19, 23 | Tim | -- |
| RTC (DS1307) | 21, 22 (I2C Bus 1) | Tim | https://wiki.seeedstudio.com/Grove-RTC/ |
| HTTP Connection | -- | Tim | -- |
| Waterlevel Sensor Main Tank | 21, 22 (I2C Bus 1) | Lena | https://wiki.seeedstudio.com/Grove-Water-Level-Sensor/ |
| Waterlevel Sensor Spare Tank | 25, 26 (I2C Bus 2) | Lena | https://wiki.seeedstudio.com/Grove-Water-Level-Sensor/ |
| TDS Sensor | 36 (ADC1_CH0) | Lena | https://wiki.seeedstudio.com/Grove-TDS-Sensor/ |
| Enviromental Sensor (Temp. and Humidity) | 21, 22 (I2C Bus 1) | Nico | https://wiki.seeedstudio.com/Grove-Temperature_Humidity_Pressure_Gas_Sensor_BME680/ |
| Pump (Relay) | 32 | Nico | https://wiki.seeedstudio.com/Grove-Relay/ |
| Light (Relay) | 33 | Nico | https://wiki.seeedstudio.com/Grove-Relay/, https://www.berrybase.de/adafruit-tauchbare-3v-dc-wasserpumpe-vertikal |
| Telegram | -- | Nico | -- |


### READ und WRITE-Zugriffe der Tasks
|Task|RTC-API|global_sensor_data|global_sensor_config|SD-Card
|:---:|:---:|:---:|:---:|:---:|
|Webserver-Task|--|READ|WRITE|READ|
|RTC-Synchronize-Task|WRITE|--|--|--|
|Light-Task|READ|--|READ|--|
|Data-Logging-Task|READ|READ|--|WRITE|
|Telegram-Task|--|READ|READ|--|
|Measure-and-Handle-Task (Sensoren)|--|READ & WRITE|READ|


## Vorbereitung

Getestet wurde das Projekt in Visual Studio Code mit dem PlatformIO Plugin und dem Espressif IoT Development Framework (ESP-IDF) bzw. espressif32 als Platform in der Version 6.9.0. Sollte es beim Build zu Problemen kommen, dann bitte die Version prüfen. Auch muss die unten beschriebene ``config.h`` Datei vorhanden sein. Es könnte zusätzlich ein ``Clean`` oder ``Full Clean``bei den Project Tasks beim PlatformIO Plugin helfen. Außerdem muss der Monitor Port in der Datei ``platformio.ini`` entsprechend angepasst werden.

### Konfigurationsdatei
Das Projekt erwartet eine ``config.h`` Datei auf oberster Ebene mit folgender Struktur:
```
#define ESP_WIFI_SSID "Dein-WLAN"
#define ESP_WIFI_PASS "Dein-WLAN-Passwort"
#define TELEGRAM_BOT_TOKEN "<Dein Telegram Bot Token>"
#define TELEGRAM_BOT_ID <Deine Telegram Bot ID>
#define TELEGRAM_MAIN_CHAT_ID <Deine Telegram Chat ID>
```

### Anschlüsse
Siehe auch die genauen GPIO Pins in der ersten Tabelle dieser Datei.
![Verbindunen ESP32](/assets/esp32-connections.png)


## HTML-Gzip-Header Konvertierung
Bei Änderungen an den HTML Dateien müssen diese erneut konvertiert werden.

Benötigt Programm: Gzip

Am besten gzip über die WSL mittel des Befehls installieren:
```
sudo apt update && sudo apt install gzip
```

Im Verzeichnis, wo die Datei liegt (hier: src/webserver/html/) den Befehl ausführen:
```
gzip -k <HTML-Dateiname>.html
```
Man erhält die Datei \<HTML-Dateiname>.html.gz

Anschließend mittels des Befehls die Header-Datei erstellen (dafür muss vim installiert sein):
```
xxd -i <Html-Dateiname>.html.gz > <Html-Dateiname>_html_gz.h
```
Nun kann man die Headerdatei in die webserver.c einbinden und die angegebene Variable und dessen Länge in der httpd_resp_send-Funktion mit senden, ohne dass es Probleme gibt.

### Befehl zum Updaten aller drei Html-Dateien nach Nutzung
````
gzip -k home.html; xxd -i home.html.gz > home_html_gz.h; gzip -k config.html; xxd -i config.html.gz > config_html_gz.h; gzip -k history.html; xxd -i history.html.gz > history_html_gz.h; 
````