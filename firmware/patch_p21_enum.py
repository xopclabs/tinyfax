"""Skip the optional string requests that stall P21 USB enumeration."""

import sys
from pathlib import Path


source, output = map(Path, sys.argv[1:])
text = source.read_text()
changes = (
    ("    uint8_t new_dev_addr;", "    bool skip_p21_strings;\n    uint8_t new_dev_addr;"),
    (
        "    ret = usbh_dev_set_desc(dev_hdl, dev_desc);",
        "    p_enum_driver->single_thread.dev_params.skip_p21_strings =\n"
        "        dev_desc->idVendor == 0x28e9 && dev_desc->idProduct == 0x0289;\n"
        "    ret = usbh_dev_set_desc(dev_hdl, dev_desc);",
    ),
    (
        "                next_stage = last_stage + 1;",
        "                next_stage = last_stage + 1;\n"
        "                if (next_stage == ENUM_STAGE_GET_SHORT_LANGID_TABLE &&\n"
        "                        p_enum_driver->single_thread.dev_params.skip_p21_strings) {\n"
        "                    next_stage = ENUM_STAGE_SET_CONFIG;\n"
        "                }",
    ),
)
for old, new in changes:
    if text.count(old) != 1:
        raise SystemExit(f"Unsupported ESP-IDF USB enumeration source: expected one match for {old!r}")
    text = text.replace(old, new)
output.write_text(text)
