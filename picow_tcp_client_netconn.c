#include "lwip/api.h"

#include <string.h>
#include <time.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

#include "lwip/pbuf.h"
#include "lwip/tcp.h"

#include "FreeRTOS.h"
#include "task.h"

#define TCP_PORT 4241

void start_tcp_client()
{
    struct netconn *conn;
    struct netbuf *buf;
    void *data;
    u16_t len;

    conn = netconn_new(NETCONN_TCP);
    ip_addr_t remote_addr;

    ip4addr_aton(TEST_TCP_SERVER_IP, &remote_addr);
    netconn_connect(conn, &remote_addr, TCP_PORT);

    // const char *msg = "GET / HTTP/1.0\r\n\r\n";
    // netconn_write(conn, msg, strlen(msg), NETCONN_COPY);

    if (netconn_recv(conn, &buf) == ERR_OK)
    {
        do
        {
            netbuf_data(buf, &data, &len);
            printf("%.*s\n", len, (char *)data);
        } while (netbuf_next(buf) >= 0);
        netconn_write(conn, data, len, NETCONN_COPY);

        netbuf_delete(buf);
    }

    netconn_close(conn);
    netconn_delete(conn);
}

/* Task that owns the FreeRTOS-backed async context */
static void blink_task(void *unused)
{

    if (cyw43_arch_init())
    {
        printf("failed to initialise\n");
        return;
    }

    cyw43_arch_enable_sta_mode();

    printf("Connecting to Wi-Fi...\n");
    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, CYW43_AUTH_WPA2_AES_PSK, 30000))
    {
        printf("failed to connect.\n");
        vTaskDelete(NULL);
        return;
    }
    else
    {
        printf("Connected.\n");
    }
    start_tcp_client();
    cyw43_arch_deinit();
    vTaskDelete(NULL);
    return;
}

int main()
{
    stdio_init_all();

    // Create our blink task
    xTaskCreate(blink_task,
                "BlinkTask",
                1024, // stack words
                NULL,
                tskIDLE_PRIORITY + 1,
                NULL);

    // Start FreeRTOS scheduler
    vTaskStartScheduler();

    // We should never get here
    for (;;)
        tight_loop_contents();
}