#include "hotspot_dns.h"

#include <stdint.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

static int server = -1;

static void reply(void *unused)
{
    int fd = server;
    for (;;) {
        struct sockaddr_in peer;
        socklen_t peer_size = sizeof(peer);
        uint8_t msg[512];
        ssize_t len = recvfrom(fd, msg, sizeof(msg) - 16, 0, (struct sockaddr *)&peer, &peer_size);
        if (len < 0) break;
        if (len < 17 || (msg[2] & 0xf8) || msg[4] || msg[5] != 1) continue;
        size_t end = 12;
        while (end < len && msg[end] > 0 && msg[end] <= 63) end += 1 + msg[end];
        if (end + 5 > len || msg[end]) continue;
        size_t question = end + 5;
        bool ipv4 = msg[end + 1] == 0 && msg[end + 2] == 1 && msg[end + 3] == 0 && msg[end + 4] == 1;
        msg[2] = 0x81;
        msg[3] = 0;
        memset(msg + 6, 0, 6);
        if (ipv4) {
            msg[7] = 1;
            const uint8_t answer[] = {0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 0, 0, 0, 4, 192, 168, 4, 1};
            memcpy(msg + question, answer, sizeof(answer));
            question += sizeof(answer);
        }
        sendto(fd, msg, question, 0, (struct sockaddr *)&peer, peer_size);
    }
    close(fd);
    vTaskDelete(NULL);
}

bool tf_hotspot_dns_start(void)
{
    server = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (server < 0) return false;
    struct sockaddr_in local = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = inet_addr("192.168.4.1")};
    if (!bind(server, (struct sockaddr *)&local, sizeof(local)) &&
        xTaskCreate(reply, "hotspot_dns", 3072, NULL, 3, NULL) == pdPASS) return true;
    close(server);
    server = -1;
    return false;
}

void tf_hotspot_dns_stop(void)
{
    if (server >= 0) shutdown(server, SHUT_RDWR);
    server = -1;
}
