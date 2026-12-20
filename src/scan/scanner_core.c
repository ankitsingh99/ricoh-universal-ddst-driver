#include "scanner_core.h"

#include <stdlib.h>
#include <string.h>

struct scanner_device {
    scanner_identity_t id;
    RicohScanner *backend;
    scanner_parameters_t params;
    int active;
    int cancelled;
};

int scanner_discover(scanner_device_list_t *out)
{
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    /* Source-confirmed RtScan PIDs (all currently E1_PROTOCOL_INFERRED, verified=0). */
    const scanner_identity_t known[] = {
        { 0x05ca, 0x044f, "Ricoh SP 210SU/211SU/212SU/213SU", 0 },
        { 0x05ca, 0x042c, "Ricoh Aficio SP 100SU", 0 },
        { 0x05ca, 0x0448, "Ricoh Aficio SP 111SU/112SU", 0 },
    };
    out->count = sizeof(known) / sizeof(known[0]);
    memcpy(out->items, known, sizeof(known));
    return 0;
}

int scanner_open(const scanner_identity_t *id, RicohScanner *backend, scanner_device_t **out)
{
    if (!id || !out) return -1;
    scanner_device_t *dev = (scanner_device_t *)calloc(1, sizeof(*dev));
    if (!dev) return -1;
    dev->id = *id;
    dev->backend = backend;
    *out = dev;
    return 0;
}

int scanner_get_capabilities(scanner_device_t *dev, scanner_capabilities_t *out)
{
    if (!dev || !out) return -1;
    memset(out, 0, sizeof(*out));
    out->dpi_list[0] = 300;
    out->dpi_list[1] = 600;
    out->dpi_count = 2;
    out->supports_gray = 1;
    out->supports_color = 1;
    out->max_width_px_300 = 2550;
    out->max_height_px_300 = 3508;
    return 0;
}

int scanner_set_parameters(scanner_device_t *dev, const scanner_parameters_t *params)
{
    if (!dev || !params) return -1;
    if (params->dpi != 300 && params->dpi != 600) return -1;
    if (params->channels != 1 && params->channels != 3) return -1;
    if (params->bits_per_channel != 8) return -1;
    dev->params = *params;
    return 0;
}

int scanner_start(scanner_device_t *dev)
{
    if (!dev || !dev->backend) return -1;
    dev->cancelled = 0;
    dev->active = 1;
    return 0;
}

int scanner_read(scanner_device_t *dev, uint8_t *buffer, size_t capacity, size_t *bytes_read)
{
    if (!dev || !bytes_read || (!buffer && capacity > 0)) return -1;
    *bytes_read = 0;
    if (dev->cancelled || !dev->active) return -1;
    /* Acquisition delegates to RicohScanner sink/transport when wired via SANE/eSCL. */
    return 0;
}

int scanner_cancel(scanner_device_t *dev)
{
    if (!dev) return -1;
    dev->cancelled = 1;
    dev->active = 0;
    return 0;
}

void scanner_close(scanner_device_t *dev)
{
    if (!dev) return;
    dev->active = 0;
    free(dev);
}
