#pragma once

#include <stdbool.h>

#ifdef TINYFAX_USB_PREVIEW
void tf_setup_qr_preview(void);
#endif
#ifdef TINYFAX_P21
bool tf_setup_qr_enqueue(void);
#endif
