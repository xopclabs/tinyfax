#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "firmware_update.h"
#ifdef TINYFAX_P21
#include "job_delivery_gate.h"
#include "p21_usb.h"
#else
#include "driver/usb_serial_jtag.h"
#endif
#include "freertos/FreeRTOS.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "mdns.h"
#include "mqtt_client.h"
#include "mqtt5_client.h"
#include "nvs_flash.h"
#include "secure_receiver.h"
#include "secure_directory.h"
#include "secure_job.h"
#include "member_config.h"
#include "member_mqtt.h"
#include "member_enrollment.h"
#include "member_settings.h"
#include "setup_qr.h"
#include "settings_reset.h"

static const char *tag = "tinyfax";
static const char *inbox = "tinyfax-test/inbox/bob/from/alice";
static EventGroupHandle_t network;
static int subscription_id;
static const EventBits_t has_ip = BIT0;

#ifdef TINYFAX_P21
static atomic_bool diagnostics_online;
static atomic_uint diagnostics_connection;
static esp_mqtt_client_handle_t job_client;

bool tinyfax_mqtt_before_puback(esp_mqtt_client_handle_t client, int packet_id)
{
    (void)packet_id;
    if (client != job_client) return true;
    TickType_t started = xTaskGetTickCount();
    for (;;) {
        bool work_pending = tf_member_mqtt_job_pending() || p21_usb_busy();
        enum job_ack_action action = job_ack_decision(atomic_load(&diagnostics_online), p21_usb_ready(),
                                                      work_pending, xTaskGetTickCount() - started >= pdMS_TO_TICKS(20000));
        if (tf_member_mqtt_job_needs_redelivery()) return false;
        if (action != JOB_ACK_WAIT) return action == JOB_ACK_SEND;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static void job_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    tf_member_mqtt_job_event(data);
}

static void p21_diagnostics_tick(esp_mqtt_client_handle_t client)
{
    static TickType_t last_check;
    static TickType_t last_publish;
    static unsigned published_connection;
    static char published[256];
    TickType_t now = xTaskGetTickCount();
    if (!atomic_load(&diagnostics_online) || now - last_check < pdMS_TO_TICKS(1000)) return;
    last_check = now;
    unsigned connection = atomic_load(&diagnostics_connection);
    char status[sizeof(published)];
    p21_usb_status(status, sizeof(status));
    if (connection == published_connection && !strcmp(status, published) &&
        now - last_publish < pdMS_TO_TICKS(600000)) return;
    char topic[TF_MEMBER_TOPIC_MAX];
    snprintf(topic, sizeof(topic), "%s/firmware/status/%s/p21", tf_member.root, tf_member.id);
    if (esp_mqtt_client_enqueue(client, topic, status, 0, 1, true, true) >= 0) {
        strcpy(published, status);
        published_connection = connection;
        last_publish = now;
    }
}
#endif

static char presence_topic[TF_MEMBER_TOPIC_MAX];
static atomic_uint presence_connection;
extern int tinyfax_mqtt_enqueue_online(esp_mqtt_client_handle_t client, const char *topic);

static void presence_tick(esp_mqtt_client_handle_t client)
{
    static unsigned attempted_connection, named_connection;
    static TickType_t last_attempt;
    static TickType_t retry_interval;
    unsigned connection = atomic_load(&presence_connection);
    TickType_t now = xTaskGetTickCount();
    if (!connection || (connection == attempted_connection && now - last_attempt < retry_interval)) return;
    attempted_connection = connection;
    last_attempt = now;
    retry_interval = pdMS_TO_TICKS(tinyfax_mqtt_enqueue_online(client, presence_topic) >= 0 ? 10000 : 1000);
    if (!tf_reset_active() && named_connection != connection) {
        char name[TF_DISPLAY_NAME_SIZE], topic[TF_MEMBER_TOPIC_MAX];
        if (tf_settings_display_name(name)) {
            snprintf(topic, sizeof(topic), "%s/name/%s", tf_member.root, tf_member.id);
            if (esp_mqtt_client_enqueue(client, topic, name, 0, 1, true, true) >= 0) named_connection = connection;
        }
    }
}

static void mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t event = data;
    if (tf_member.id[0]) {
        if (id == MQTT_EVENT_CONNECTED) {
            atomic_fetch_add(&presence_connection, 1);
        }
#ifdef TINYFAX_P21
        if (id == MQTT_EVENT_CONNECTED) {
            atomic_fetch_add(&diagnostics_connection, 1);
            atomic_store(&diagnostics_online, true);
        } else if (id == MQTT_EVENT_DISCONNECTED) atomic_store(&diagnostics_online, false);
#endif
        tf_member_mqtt_event(event);
        tf_reset_event(event);
        if (!tf_reset_active()) tf_enrollment_event(event);
        tf_update_event(event);
        return;
    }
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(tag, "MQTT connected");
        tf_directory_connection(event->client);
        if (event->session_present) {
            ESP_LOGI(tag, "Inbox ready (session resumed)");
        } else {
            ESP_LOGI(tag, "MQTT session absent; subscribing");
            subscription_id = esp_mqtt_client_subscribe(event->client, inbox, 1);
            if (subscription_id < 0) {
                ESP_LOGE(tag, "Inbox subscribe could not be sent");
            }
        }
        break;
    case MQTT_EVENT_SUBSCRIBED:
        if (subscription_id != event->msg_id) break;
        if (event->data_len == 1 && event->data[0] == 1) {
            ESP_LOGI(tag, "Inbox ready (QoS 1 subscribed)");
        } else {
            ESP_LOGE(tag, "Inbox subscribe was not granted at QoS 1");
        }
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(tag, "MQTT disconnected");
        tf_directory_connection(NULL);
        break;
    case MQTT_EVENT_DATA:
        if (tf_directory_receive(event)) break;
        if (event->current_data_offset == 0 && event->data_len == event->total_data_len &&
            event->data_len >= 3 && !memcmp(event->data, "TFJ", 3) && !event->retain) {
            tf_receiver_job((const uint8_t *)event->data, event->data_len);
            break;
        }
        if (event->current_data_offset == 0 && event->data_len == event->total_data_len &&
            event->data_len > 0 && event->data_len <= 128 && !event->retain) {
            const char *separator = memchr(event->data, ' ', event->data_len);
            if (separator && separator > event->data) {
                const char *payload = separator + 1;
                int payload_len = event->data_len - (payload - event->data);
                if (payload_len == sizeof("tinyfax transport test") - 1 &&
                    !memcmp(payload, "tinyfax transport test", payload_len)) {
                    ESP_LOGI(tag, "Device receipt: id=%.*s payload=%.*s", (int)(separator - event->data),
                             event->data, payload_len, payload);
                }
            }
        }
        break;
    }
}

struct settings {
    char ssid[33];
    char password[65];
    char token[512];
};

#ifndef TINYFAX_P21
static bool read_field(const cJSON *json, const char *name, char *out, size_t size)
{
    const cJSON *field = cJSON_GetObjectItemCaseSensitive(json, name);
    if (!cJSON_IsString(field) || strlen(field->valuestring) >= size) {
        return false;
    }
    strcpy(out, field->valuestring);
    return true;
}
#endif

static void load_settings(struct settings *settings)
{
    nvs_handle_t store;
    ESP_ERROR_CHECK(nvs_open("tinyfax", NVS_READWRITE, &store));
    size_t size = sizeof(*settings);
    esp_err_t result = nvs_get_blob(store, "bench", settings, &size);
    bool saved = result == ESP_OK && size == sizeof(*settings);
    ESP_ERROR_CHECK(saved || result == ESP_ERR_NVS_NOT_FOUND ? ESP_OK :
                    result == ESP_OK ? ESP_ERR_INVALID_SIZE : result);
    ESP_ERROR_CHECK(!saved || (memchr(settings->ssid, 0, sizeof(settings->ssid)) &&
        memchr(settings->password, 0, sizeof(settings->password)) &&
        memchr(settings->token, 0, sizeof(settings->token))) ? ESP_OK : ESP_ERR_INVALID_SIZE);

#ifdef TINYFAX_P21
    nvs_close(store);
    ESP_ERROR_CHECK(tf_member.id[0] ? ESP_OK : ESP_ERR_INVALID_STATE);
#else
    usb_serial_jtag_driver_config_t usb = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
    ESP_LOGI(tag, "USB provisioning ready");
    static char line[2400];
    size_t used = 0;
    for (;;) {
        char byte;
        if (usb_serial_jtag_read_bytes(&byte, 1, (saved || tf_member.id[0]) ? pdMS_TO_TICKS(5000) : portMAX_DELAY) != 1) {
            if (saved || tf_member.id[0]) {
                nvs_close(store);
                return;
            }
            continue;
        }
        if (byte != '\n' && byte != '\r') {
            if (used < sizeof(line) - 1) {
                line[used++] = byte;
            }
            continue;
        }
        if (!used) {
            continue;
        }
        line[used] = 0;
        cJSON *json = used < sizeof(line) - 1 ? cJSON_ParseWithOpts(line, NULL, true) : NULL;
        used = 0;
        if (cJSON_GetObjectItemCaseSensitive(json, "member")) {
            bool provisioned = tf_member_provision(json);
            cJSON_Delete(json);
            explicit_bzero(line, sizeof(line));
            ESP_LOGI(tag, "%s", provisioned ? "Member identity saved" : "Member identity rejected");
            continue;
        }
        struct settings next = {0};
        bool ok = read_field(json, "ssid", next.ssid, sizeof(next.ssid)) &&
                  read_field(json, "password", next.password, sizeof(next.password)) &&
                  (tf_member.id[0] || read_field(json, "token", next.token, sizeof(next.token))) &&
                  next.ssid[0] && (tf_member.id[0] || next.token[0]);
        cJSON_Delete(json);
        memset(line, 0, sizeof(line));
        if (!ok) {
            ESP_LOGW(tag, "Invalid provisioning input");
            continue;
        }
        *settings = next;
        ESP_ERROR_CHECK(nvs_set_blob(store, "bench", settings, sizeof(*settings)));
        ESP_ERROR_CHECK(nvs_commit(store));
        nvs_close(store);
        ESP_LOGI(tag, "Provisioning saved");
        return;
    }
#endif
}

static void network_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED && tf_member.id[0]) tf_settings_joined();
    if (base == WIFI_EVENT && (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED)) {
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *ip = data;
        ESP_LOGI(tag, "Wi-Fi connected; Settings: http://" IPSTR "/", IP2STR(&ip->ip_info.ip));
        xEventGroupSetBits(network, has_ip);
    }
}

#ifndef TINYFAX_P21
static bool preview_command(char command)
{
#ifdef TINYFAX_USB_PREVIEW
    if (command == 'Q') {
        if (tf_member.id[0] && tf_settings_setup_available()) tf_setup_qr_preview();
        else tf_preview_no_setup();
        return true;
    }
#endif
    return false;
}
#endif

void app_main(void)
{
#ifndef TINYFAX_P21
    ESP_LOGI(tag, "USB console ready");
#endif
    tf_update_start_boot_deadline();
    ESP_ERROR_CHECK(nvs_flash_init());
    tf_member_load();
    if (tf_member.id[0]) ESP_ERROR_CHECK(tf_reset_init() ? ESP_OK : ESP_FAIL);
    struct settings settings = {0};
    load_settings(&settings);
#ifdef TINYFAX_P21
    ESP_ERROR_CHECK(p21_usb_start());
#endif
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    if (tf_member.id[0]) esp_netif_create_default_wifi_ap();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    network = xEventGroupCreate();
    ESP_ERROR_CHECK(network ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, network_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, network_event, NULL));
    wifi_config_t config = {0};
    memcpy(config.sta.ssid, settings.ssid, strlen(settings.ssid));
    memcpy(config.sta.password, settings.password, strlen(settings.password));
    if (tf_member.id[0]) {
        ESP_ERROR_CHECK(tf_member_mqtt_init() && tf_enrollment_init() && tf_update_init() ? ESP_OK : ESP_FAIL);
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
        wifi_config_t hotspot = {0};
        char hostname[TF_LOCAL_NAME_SIZE];
        tf_member_local_name(hostname);
        memcpy(hotspot.ap.ssid, hostname, strlen(hostname));
        memcpy(hotspot.ap.password, tf_member.hotspot_password, strlen(tf_member.hotspot_password));
        hotspot.ap.authmode = WIFI_AUTH_WPA2_PSK;
        hotspot.ap.max_connection = 4;
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &hotspot));
        ESP_LOGI(tag, "Setup hotspot: %s, Settings: http://192.168.4.1/", hotspot.ap.ssid);
    } else ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
    if (tf_member.id[0]) {
        ESP_ERROR_CHECK(tf_settings_start() && tf_update_confirm_and_start() ? ESP_OK : ESP_FAIL);
        char hostname[TF_LOCAL_NAME_SIZE];
        tf_member_local_name(hostname);
        if (mdns_init() != ESP_OK || mdns_hostname_set(hostname) != ESP_OK ||
            mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0) != ESP_OK) {
            ESP_LOGW(tag, "Could not advertise local Tinyfax hostname");
        } else ESP_LOGI(tag, "Local Tinyfax app: http://%s.local/", hostname);
    }
#ifdef TINYFAX_P21
    bool setup_sheet_queued = false;
#endif
    while (!(xEventGroupWaitBits(network, has_ip, pdFALSE, pdTRUE, pdMS_TO_TICKS(250)) & has_ip)) {
        if (tf_member.id[0]) tf_settings_tick();
#ifdef TINYFAX_P21
        if (!setup_sheet_queued && tf_settings_needs_setup_sheet() && p21_usb_ready()) setup_sheet_queued = tf_setup_qr_enqueue();
#else
        char command;
        if (usb_serial_jtag_read_bytes(&command, 1, 0) == 1) preview_command(command);
#endif
    }

    if (tf_member.id[0]) tf_settings_wifi_succeeded();

    esp_sntp_config_t ntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    ESP_ERROR_CHECK(esp_netif_sntp_init(&ntp));
    while (esp_netif_sntp_sync_wait(pdMS_TO_TICKS(250)) != ESP_OK) {
        if (tf_member.id[0]) tf_settings_tick();
#ifndef TINYFAX_P21
        char command;
        if (usb_serial_jtag_read_bytes(&command, 1, 0) == 1) preview_command(command);
#endif
    }

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_STA, mac));
    char client_id[48];
    snprintf(client_id, sizeof(client_id), "tinyfax-rx-%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    if (tf_member.id[0]) snprintf(client_id, sizeof(client_id), "tinyfax-member-%s", tf_member.id);
    esp_mqtt_client_config_t mqtt = {
        .broker.address.uri = "mqtts://mqtt.flespi.io:8883",
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.client_id = client_id,
        .credentials.username = tf_member.id[0] ? tf_member.device_token : settings.token,
        .session.protocol_ver = MQTT_PROTOCOL_V_5,
        .session.disable_clean_session = true,
        .session.keepalive = 10,
        .task.stack_size = 8192,
        // ESP-MQTT advertises its receive buffer as the MQTT 5 packet limit.
#ifdef TINYFAX_P21
        .buffer.size = 12288,
#else
        .buffer.size = TF_JOB_MAX + 256,
#endif
        .buffer.out_size = 8192,
        .network.timeout_ms = 5000,
        .network.reconnect_timeout_ms = 3000,
    };
#ifdef TINYFAX_P21
    char management_id[64];
    snprintf(management_id, sizeof(management_id), "tinyfax-management-%s", tf_member.id);
    mqtt.credentials.client_id = management_id;
    mqtt.session.disable_clean_session = false;
#endif
    if (tf_member.id[0]) {
        snprintf(presence_topic, sizeof(presence_topic), "%s/presence/%s", tf_member.root, tf_member.id);
        mqtt.session.last_will.topic = presence_topic;
        mqtt.session.last_will.msg = "offline";
        mqtt.session.last_will.qos = 1;
        mqtt.session.last_will.retain = true;
    }
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&mqtt);
    ESP_ERROR_CHECK(client ? ESP_OK : ESP_ERR_NO_MEM);
    esp_mqtt5_connection_property_config_t session = {
        .session_expiry_interval = 600,
#ifdef TINYFAX_P21
        .maximum_packet_size = TF_JOB_MAX + 256,
#endif
    };
    ESP_ERROR_CHECK(esp_mqtt5_client_set_connect_property(client, &session));
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event, NULL));
    tf_receiver_start();
    if (!tf_member.id[0]) tf_directory_init();
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));
#ifdef TINYFAX_P21
    mqtt.credentials.client_id = client_id;
    mqtt.session.last_will.topic = NULL;
    mqtt.session.last_will.msg = NULL;
    mqtt.session.disable_clean_session = true;
    mqtt.session.keepalive = 30;
    job_client = esp_mqtt_client_init(&mqtt);
    ESP_ERROR_CHECK(job_client ? ESP_OK : ESP_ERR_NO_MEM);
    const esp_mqtt5_connection_property_config_t job_session = {
        .session_expiry_interval = 48 * 60 * 60,
        .maximum_packet_size = TF_JOB_MAX + 256,
        .receive_maximum = 1,
    };
    ESP_ERROR_CHECK(esp_mqtt5_client_set_connect_property(job_client, &job_session));
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(job_client, ESP_EVENT_ANY_ID, job_event, NULL));
    bool jobs_started = false;
#endif

    for (;;) {
        if (tf_member.id[0]) {
            tf_reset_tick(client);
            presence_tick(client);
            tf_member_mqtt_tick();
            if (!tf_reset_active()) tf_enrollment_tick();
            tf_settings_tick();
        }
        else tf_directory_tick();
#ifdef TINYFAX_P21
        p21_diagnostics_tick(client);
        bool ready = job_connection_ready(atomic_load(&diagnostics_online), p21_usb_ready());
        if (ready != jobs_started) {
            esp_err_t error = ready ? esp_mqtt_client_start(job_client) : esp_mqtt_client_stop(job_client);
            if (error == ESP_OK) {
                jobs_started = ready;
                if (!ready) tf_member_mqtt_job_stopped();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
#else
        // The bench console can interrupt Wi-Fi while the board stays powered.
        char command;
        if (usb_serial_jtag_read_bytes(&command, 1, pdMS_TO_TICKS(100)) != 1) continue;
        if (preview_command(command)) continue;
        if (command == '~') {
            esp_restart();
        } else if (command == '!') {
            ESP_ERROR_CHECK(esp_wifi_stop());
            ESP_LOGI(tag, "Wi-Fi interruption started (40 seconds)");
            vTaskDelay(pdMS_TO_TICKS(40000));
            ESP_ERROR_CHECK(esp_wifi_start());
        } else {
            tf_receiver_console(command);
        }
#endif
    }
}
