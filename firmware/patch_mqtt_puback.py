"""Scope MQTT publish expiry and gate inbound P21 job acknowledgment."""

import sys
from pathlib import Path

source, output = map(Path, sys.argv[1:3])
mode = sys.argv[3]
text = source.read_text()
marker = '            if (msg_qos == 1) {\n'
if mode == 'p21':
    if text.count(marker) != 1:
        raise SystemExit('Unsupported ESP-MQTT PUBACK implementation')
    declaration = 'static esp_err_t mqtt_process_receive(esp_mqtt_client_handle_t client)'
    if text.count(declaration) != 1:
        raise SystemExit('ESP-MQTT receive function not found')
    text = text.replace(declaration, 'extern bool tinyfax_mqtt_before_puback(esp_mqtt_client_handle_t client, int packet_id);\n\n' + declaration)
    text = text.replace(marker, marker + '                if (!tinyfax_mqtt_before_puback(client, msg_id)) return ESP_FAIL;\n')

enqueue_marker = 'esp_err_t esp_mqtt_client_register_event('
if text.count(enqueue_marker) != 1 or 'xSemaphoreCreateRecursiveMutex()' not in text:
    raise SystemExit('Unsupported ESP-MQTT enqueue implementation')
output.write_text(text.replace(enqueue_marker, '''
#ifdef MQTT_PROTOCOL_5
#ifdef MQTT_DISABLE_API_LOCKS
#error Tinyfax requires MQTT API locks for per-publication properties.
#endif
int tinyfax_mqtt_enqueue_online(esp_mqtt_client_handle_t client, const char *topic)
{
    const esp_mqtt5_publish_property_config_t expiry = {.message_expiry_interval = 30};
    int result = -1;
    MQTT_API_LOCK(client);
    if (client->state == MQTT_STATE_CONNECTED &&
        esp_mqtt5_client_set_publish_property(client, &expiry) == ESP_OK) {
        result = esp_mqtt_client_enqueue(client, topic, "online", 0, 1, true, true);
        client->mqtt5_config->publish_property_info = NULL;
    }
    MQTT_API_UNLOCK(client);
    return result;
}
#endif

''' + enqueue_marker))
