/*
 * Experimental CUPS 3.0 / PAPPL Printer Application adapter (Workstream C).
 *
 * Status: EXPERIMENTAL — requires libpappl >= 1.4 (`make pappl`).
 * Reuses libricohwire device_quirks matching and framing helpers instead of
 * duplicating protocol encoders. Advertises only verified/safe capabilities.
 *
 * Note: libpappl is not installed in the default macOS audit environment;
 * compilation requires a Linux/macOS host with libpappl development headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "ricohwire.h"

#ifdef HAVE_PAPPL
#include <pappl/pappl.h>
#include <stdio.h>
#include <string.h>

static const char *const k_driver_names[] = {
    "ricoh-sp-200-ddst",
    "ricoh-sp-150-lhpl",
    "lenovo-lj2268-lhpl",
};

static bool ricoh_pappl_driver_cb(pappl_system_t *system, const char *driver_name,
                                  const char *device_uri, const char *device_id,
                                  pappl_pr_driver_data_t *data, ipp_t **attrs,
                                  void *cbdata)
{
    (void)system; (void)device_uri; (void)attrs; (void)cbdata;
    ricoh_match_result_t m = ricoh_match_device(0, 0, device_id ? device_id : driver_name);
    if (!m.quirk || !data)
        return false;

    memset(data, 0, sizeof(*data));
    data->make_and_model[0] = '\0';
    snprintf(data->make_and_model, sizeof(data->make_and_model),
             "Ricoh Universal (%s, %s)", m.quirk->model_id,
             ricoh_proto_name(m.quirk->protocol));
    data->ppm = 22;
    data->num_resolution = 1;
    data->x_resolution[0] = 600;
    data->y_resolution[0] = 600;
    data->x_default = 600;
    data->y_default = 600;
    data->color_supported = PAPPL_COLOR_MODE_MONOCHROME | PAPPL_COLOR_MODE_AUTO;
    data->color_default = PAPPL_COLOR_MODE_MONOCHROME;
    data->sides_supported = PAPPL_SIDES_ONE_SIDED;
    data->sides_default = PAPPL_SIDES_ONE_SIDED;
    return true;
}

int main(int argc, char *argv[])
{
    return papplMainloop(argc, argv,
                         "0.3.0",
                         "Ricoh Universal DDST/LHPL Printer Application (Experimental)",
                         0, NULL, NULL,
                         NULL, NULL,
                         NULL, NULL,
                         ricoh_pappl_driver_cb,
                         NULL);
}
#else
#include <stdio.h>
int main(void)
{
    fprintf(stderr,
            "ricoh-pappl: experimental adapter built without libpappl.\n"
            "Install libpappl-dev and rebuild with HAVE_PAPPL=1.\n");
    return 1;
}
#endif
