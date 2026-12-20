/*
 * Unit tests for normalized raster contract, job lifecycle FSM (outcome_unknown),
 * mock USB transport, and shared scanner core API.
 *
 * SPDX-License-Identifier: MIT
 */

#include "ricoh_raster.h"
#include "ricoh_job.h"
#include "ricoh_transport.h"
#include "scanner_core.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    /* 1. Normalized raster contract */
    ricoh_raster_page_t page;
    assert(ricoh_raster_alloc(&page, 64, 16, 600, 600, RICOH_CS_MONO_K) == RICOH_ERR_OK);
    assert(ricoh_raster_validate(&page) == RICOH_ERR_OK);
    page.bytes_per_line = 2;
    assert(ricoh_raster_validate(&page) == RICOH_ERR_INVALID_RASTER);
    ricoh_raster_free(&page);
    assert(ricoh_raster_alloc(&page, 0, 16, 600, 600, RICOH_CS_MONO_K) == RICOH_ERR_INVALID_ARG);
    assert(ricoh_raster_alloc(&page, 32768, 32768, 600, 600, RICOH_CS_RGB_24) == RICOH_ERR_OVERFLOW);

    /* 2. Job lifecycle FSM & outcome_unknown safety */
    ricoh_job_t job;
    ricoh_job_init(&job, 42);
    assert(ricoh_job_transition(&job, RICOH_JOB_VALIDATING, RICOH_ERR_OK));
    assert(ricoh_job_transition(&job, RICOH_JOB_QUEUED, RICOH_ERR_OK));
    assert(ricoh_job_transition(&job, RICOH_JOB_PROCESSING, RICOH_ERR_OK));
    assert(ricoh_job_transition(&job, RICOH_JOB_SENDING, RICOH_ERR_OK));
    /* Ambiguous disconnect after 1024 bytes sent -> OUTCOME_UNKNOWN, NO auto-retry */
    assert(ricoh_job_record_send_failure(&job, 1024, RICOH_ERR_DISCONNECTED));
    assert(job.state == RICOH_JOB_OUTCOME_UNKNOWN);
    assert(job.requires_manual_retry == 1);
    assert(ricoh_job_can_auto_retry(&job) == 0);
    assert(!ricoh_job_transition(&job, RICOH_JOB_QUEUED, RICOH_ERR_OK));

    /* Pre-send abort (0 bytes sent) -> ABORTED, safe to auto-retry */
    ricoh_job_init(&job, 43);
    assert(ricoh_job_transition(&job, RICOH_JOB_VALIDATING, RICOH_ERR_OK));
    assert(ricoh_job_transition(&job, RICOH_JOB_QUEUED, RICOH_ERR_OK));
    assert(ricoh_job_transition(&job, RICOH_JOB_PROCESSING, RICOH_ERR_OK));
    assert(ricoh_job_transition(&job, RICOH_JOB_SENDING, RICOH_ERR_OK));
    assert(ricoh_job_record_send_failure(&job, 0, RICOH_ERR_USB_TIMEOUT));
    assert(job.state == RICOH_JOB_ABORTED);
    assert(ricoh_job_can_auto_retry(&job) == 1);

    /* 3. Scripted mock USB transport */
    ricoh_mock_usb_t mock;
    ricoh_mock_usb_init(&mock, 0x02, 0x82);
    uint8_t reply[4] = { 0x01, 0x02, 0x03, 0x04 };
    assert(ricoh_mock_usb_add_write(&mock, 0x02, 4, RICOH_ERR_OK));          /* short transfer */
    assert(ricoh_mock_usb_add_read(&mock, 0x82, reply, 4, RICOH_ERR_OK));
    assert(ricoh_mock_usb_add_write(&mock, 0x02, 0, RICOH_ERR_DISCONNECTED));
    ricoh_usb_transport_t t = ricoh_mock_usb_transport(&mock);
    uint8_t payload[8] = {0};
    ricoh_io_result_t wr = t.write_ep(t.ctx, 0x02, payload, 8, 1000);
    assert(wr.code == RICOH_ERR_SHORT_TRANSFER && wr.bytes == 4);
    assert(t.write_ep(t.ctx, 0x99, payload, 8, 1000).code == RICOH_ERR_INVALID_ARG); /* wrong endpoint */
    uint8_t inbuf[8] = {0};
    ricoh_io_result_t rd = t.read_ep(t.ctx, 0x82, inbuf, sizeof(inbuf), 1000);
    assert(rd.code == RICOH_ERR_OK && rd.bytes == 4 && memcmp(inbuf, reply, 4) == 0);
    assert(t.write_ep(t.ctx, 0x02, payload, 4, 1000).code == RICOH_ERR_DISCONNECTED);
    t.close(t.ctx);
    assert(mock.closed == 1);

    /* 4. Shared scanner core API */
    scanner_device_list_t list;
    assert(scanner_discover(&list) == 0 && list.count == 3);
    assert(list.items[0].product_id == 0x044f && list.items[0].verified == 0);
    scanner_device_t *dev = NULL;
    assert(scanner_open(&list.items[0], NULL, &dev) == 0 && dev != NULL);
    scanner_capabilities_t caps;
    assert(scanner_get_capabilities(dev, &caps) == 0 && caps.dpi_count == 2);
    scanner_parameters_t params = { 300, 2550, 3508, 1, 8, 2552 };
    assert(scanner_set_parameters(dev, &params) == 0);
    params.dpi = 123;
    assert(scanner_set_parameters(dev, &params) == -1);
    assert(scanner_cancel(dev) == 0);
    scanner_close(dev);

    printf("[PASS] Core platform tests passed (raster, job FSM, mock USB, scanner core).\n");
    return 0;
}
