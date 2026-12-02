"""Gate inbound QoS 1 acknowledgment for the Tinyfax job connection."""

import sys
from pathlib import Path

source, output = map(Path, sys.argv[1:])
text = source.read_text()
marker = '            if (msg_qos == 1) {\n'
if text.count(marker) != 1:
    raise SystemExit('Unsupported ESP-MQTT PUBACK implementation')
declaration = 'static esp_err_t mqtt_process_receive(esp_mqtt_client_handle_t client)'
if text.count(declaration) != 1:
    raise SystemExit('ESP-MQTT receive function not found')
text = text.replace(declaration, 'extern bool tinyfax_mqtt_before_puback(esp_mqtt_client_handle_t client, int packet_id);\n\n' + declaration)
output.write_text(text.replace(marker, marker + '                if (!tinyfax_mqtt_before_puback(client, msg_id)) return ESP_FAIL;\n'))
