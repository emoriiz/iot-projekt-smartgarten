// Author: Tim

#ifndef WEBSERVER_H
#define WEBSERVER_H

httpd_handle_t webserver_init();
void create_webserver_task(httpd_handle_t server);

#endif