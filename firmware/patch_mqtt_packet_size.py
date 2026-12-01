"""Allow the MQTT 5 packet limit to exceed the fragmented PUBLISH buffer."""

import sys
from pathlib import Path


source, output = map(Path, sys.argv[1:])
text = source.read_text()
start = "        if (connect_property->maximum_packet_size) {\n"
end = "        if (connect_property->receive_maximum) {\n"
if text.count(start) != 1 or text.count(end) != 1:
    raise SystemExit("Unsupported ESP-MQTT connect property implementation")
head, body = text.split(start)
old, tail = body.split(end)
if "maximum_packet_size > client->mqtt_state.in_buffer_length" not in old:
    raise SystemExit("Unexpected ESP-MQTT packet size check")
output.write_text(head + start +
                  "            client->mqtt5_config->connect_property_info.maximum_packet_size =\n"
                  "                connect_property->maximum_packet_size;\n"
                  "        } else {\n"
                  "            client->mqtt5_config->connect_property_info.maximum_packet_size = client->mqtt_state.in_buffer_length;\n"
                  "        }\n" + end + tail)
