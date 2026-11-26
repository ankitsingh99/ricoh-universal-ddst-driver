#include <assert.h>
#include <libusb-1.0/libusb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ricoh_usb_scanner.h"

typedef struct {
    uint16_t vid;
    uint16_t pid;
    uint8_t serial_index;
    char serial[32];
    int present;
    int open_result;
} FakeUsbDevice;

typedef struct {
    FakeUsbDevice devices[4];
    size_t device_count;
    int claim_result;
    int reset_result;
    int next_handle;
    void *live_handle;
    void *last_closed_handle;
    int open_count;
    int close_count;
    int claim_count;
    int release_count;
    int reset_count;
    int released_after_reset;
    int used_defunct_handle;
    int cancel;
    int interrupt_transfers;
} FakeUsb;

static FakeUsb *g_usb;

static int fake_init(void **context)
{
    *context = g_usb;
    return 0;
}

static void fake_exit(void *context)
{
    (void)context;
}

static ssize_t fake_get_device_list(void *context, void ***list)
{
    FakeUsb *usb = context;
    void **devices;
    size_t count = 0;

    for (size_t i = 0; i < usb->device_count; i++)
        if (usb->devices[i].present)
            count++;
    if (count == 0)
        return 0;
    devices = calloc(count, sizeof(*devices));
    assert(devices);
    count = 0;
    for (size_t i = 0; i < usb->device_count; i++) {
        if (!usb->devices[i].present)
            continue;
        devices[count++] = usb->devices + i;
    }
    *list = devices;
    return (ssize_t)count;
}

static void fake_free_device_list(void **list, int unref_devices)
{
    (void)unref_devices;
    free(list);
}

static int fake_get_descriptor(void *device, uint16_t *vendor,
                               uint16_t *product, uint8_t *serial_index)
{
    FakeUsbDevice *node = device;

    *vendor = node->vid;
    *product = node->pid;
    *serial_index = node->serial_index;
    return 0;
}

static int fake_open(void *device, void **handle)
{
    FakeUsbDevice *node = device;

    g_usb->open_count++;
    if (node->open_result != 0)
        return node->open_result;
    g_usb->next_handle++;
    g_usb->live_handle = node;
    *handle = node;
    return 0;
}

static void fake_close(void *handle)
{
    g_usb->close_count++;
    g_usb->last_closed_handle = handle;
    if (g_usb->live_handle == handle)
        g_usb->live_handle = NULL;
}

static int fake_get_serial(void *handle, uint8_t serial_index, char *serial,
                           size_t serial_size)
{
    FakeUsbDevice *node = handle;

    (void)serial_index;
    if (strlen(node->serial) + 1 > serial_size)
        return LIBUSB_ERROR_OVERFLOW;
    memcpy(serial, node->serial, strlen(node->serial) + 1);
    return (int)strlen(node->serial);
}

static int fake_auto_detach(void *handle, int enable)
{
    (void)handle;
    (void)enable;
    return 0;
}

static int fake_claim(void *handle, int interface_number)
{
    (void)interface_number;
    if (g_usb->live_handle != handle)
        g_usb->used_defunct_handle++;
    g_usb->claim_count++;
    return g_usb->claim_result;
}

static int fake_release(void *handle, int interface_number)
{
    (void)interface_number;
    if (g_usb->live_handle != handle)
        g_usb->released_after_reset++;
    g_usb->release_count++;
    return 0;
}

static int fake_bulk(void *handle, unsigned char endpoint, uint8_t *data,
                     int length, int *transferred, unsigned timeout_ms)
{
    (void)endpoint;
    (void)data;
    (void)length;
    (void)timeout_ms;
    if (g_usb->live_handle != handle)
        g_usb->used_defunct_handle++;
    if (g_usb->interrupt_transfers) {
        *transferred = 0;
        return LIBUSB_ERROR_INTERRUPTED;
    }
    *transferred = length;
    return 0;
}

static int fake_clear_halt(void *handle, unsigned char endpoint)
{
    (void)endpoint;
    if (g_usb->live_handle != handle)
        g_usb->used_defunct_handle++;
    return 0;
}

static int fake_reset(void *handle)
{
    g_usb->reset_count++;
    if (g_usb->live_handle != handle)
        g_usb->used_defunct_handle++;
    g_usb->live_handle = NULL;
    return g_usb->reset_result;
}

static int fake_should_cancel(void *context)
{
    return ((FakeUsb *)context)->cancel;
}

static const RicohUsbOps fake_ops = {
    fake_init,
    fake_exit,
    fake_get_device_list,
    fake_free_device_list,
    fake_get_descriptor,
    fake_open,
    fake_close,
    fake_get_serial,
    fake_auto_detach,
    fake_claim,
    fake_release,
    fake_bulk,
    fake_clear_halt,
    fake_reset,
};

static void fake_usb_init(FakeUsb *usb)
{
    memset(usb, 0, sizeof(*usb));
    usb->device_count = 1;
    usb->devices[0].vid = 0x05ca;
    usb->devices[0].pid = 0x044f;
    usb->devices[0].serial_index = 3;
    strcpy(usb->devices[0].serial, "ABC123");
    usb->devices[0].present = 1;
    g_usb = usb;
}

static void test_libusb_errors_map_to_public_results(void)
{
    assert(ricoh_usb_result(0) == RICOH_RESULT_OK);
    assert(ricoh_usb_result(LIBUSB_ERROR_ACCESS) ==
           RICOH_RESULT_ACCESS_DENIED);
    assert(ricoh_usb_result(LIBUSB_ERROR_BUSY) == RICOH_RESULT_BUSY);
    assert(ricoh_usb_result(LIBUSB_ERROR_NO_DEVICE) ==
           RICOH_RESULT_DEVICE_GONE);
    assert(ricoh_usb_result(LIBUSB_ERROR_NOT_FOUND) ==
           RICOH_RESULT_NO_DEVICE);
    assert(ricoh_usb_result(LIBUSB_ERROR_TIMEOUT) ==
           RICOH_RESULT_TIMEOUT);
    assert(ricoh_usb_result(LIBUSB_ERROR_OVERFLOW) ==
           RICOH_RESULT_OVERFLOW);
    assert(ricoh_usb_result(LIBUSB_ERROR_IO) == RICOH_RESULT_PROTOCOL);
    assert(ricoh_usb_result(LIBUSB_ERROR_PIPE) == RICOH_RESULT_PROTOCOL);
    assert(ricoh_usb_result(LIBUSB_ERROR_INTERRUPTED) ==
           RICOH_RESULT_PROTOCOL);
    assert(ricoh_usb_transfer_result(LIBUSB_ERROR_INTERRUPTED, 0) ==
           RICOH_RESULT_PROTOCOL);
    assert(ricoh_usb_transfer_result(LIBUSB_ERROR_INTERRUPTED, 1) ==
           RICOH_RESULT_CANCELLED);
}

static void test_init_exposes_complete_transport_without_opening_device(void)
{
    RicohUsbScanner scanner;
    RicohTransportOps ops;

    assert(ricoh_usb_scanner_init(NULL) == RICOH_RESULT_INVALID_ARGUMENT);
    assert(ricoh_usb_scanner_init(&scanner) == RICOH_RESULT_OK);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.context == &scanner);
    assert(ops.open && ops.close && ops.write && ops.read);
    assert(ops.clear_halts && ops.reset && ops.sleep_ms);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_reset_closes_defunct_handle_and_reclaims_same_identity(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;
    uint8_t byte = 0;

    fake_usb_init(&usb);
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_required_serial(&scanner, "ABC123");
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    assert(usb.open_count == 1);
    assert(usb.claim_count == 1);
    assert(ops.reset(ops.context) == RICOH_RESULT_OK);
    assert(usb.reset_count == 1);
    assert(usb.close_count >= 1);
    assert(usb.open_count == 2);
    assert(usb.claim_count == 2);
    assert(usb.released_after_reset == 0);
    assert(usb.used_defunct_handle == 0);
    assert(ops.write(ops.context, &byte, 1, 100).code == RICOH_RESULT_OK);
    assert(usb.used_defunct_handle == 0);
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_reset_reports_not_found_when_device_does_not_reappear(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;
    uint8_t byte = 0;
    RicohTransfer transfer;

    fake_usb_init(&usb);
    usb.reset_result = LIBUSB_ERROR_NOT_FOUND;
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    usb.devices[0].present = 0;
    assert(ops.reset(ops.context) == RICOH_RESULT_NO_DEVICE);
    assert(usb.released_after_reset == 0);
    transfer = ops.write(ops.context, &byte, 1, 100);
    assert(transfer.code == RICOH_RESULT_DEVICE_GONE ||
           transfer.code == RICOH_RESULT_INVALID_ARGUMENT);
    assert(usb.used_defunct_handle == 0);
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_reset_reports_reclaim_failure(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;

    fake_usb_init(&usb);
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    usb.claim_result = LIBUSB_ERROR_BUSY;
    assert(ops.reset(ops.context) == RICOH_RESULT_BUSY);
    assert(usb.released_after_reset == 0);
    assert(scanner.device_handle == NULL);
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_reset_continues_past_stale_vidpid_to_exact_serial(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;
    uint8_t byte = 0;

    fake_usb_init(&usb);
    usb.device_count = 2;
    usb.devices[0].vid = 0x05ca;
    usb.devices[0].pid = 0x044f;
    usb.devices[0].serial_index = 3;
    strcpy(usb.devices[0].serial, "STALE01");
    usb.devices[0].present = 1;
    usb.devices[0].open_result = LIBUSB_ERROR_NO_DEVICE;
    usb.devices[1].vid = 0x05ca;
    usb.devices[1].pid = 0x044f;
    usb.devices[1].serial_index = 3;
    strcpy(usb.devices[1].serial, "ABC123");
    usb.devices[1].present = 1;

    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_required_serial(&scanner, "ABC123");
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    assert(usb.open_count == 2);
    assert(ops.reset(ops.context) == RICOH_RESULT_OK);
    assert(usb.open_count == 4);
    assert(ops.write(ops.context, &byte, 1, 100).code == RICOH_RESULT_OK);
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_interrupted_bulk_with_cancel_is_cancelled(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;
    uint8_t byte = 0;
    RicohTransfer transfer;

    fake_usb_init(&usb);
    usb.interrupt_transfers = 1;
    usb.cancel = 1;
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_cancel(&scanner, fake_should_cancel, &usb);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    transfer = ops.read(ops.context, &byte, 1, 100);
    assert(transfer.code == RICOH_RESULT_CANCELLED);
    assert(transfer.system_code == LIBUSB_ERROR_INTERRUPTED);
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_exact_identity_rejects_other_pid_and_empty_serial(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;

    fake_usb_init(&usb);
    usb.devices[0].pid = 0x042c;
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_required_identity(&scanner, "ABC123");
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_NO_DEVICE);
    ricoh_usb_scanner_destroy(&scanner);

    fake_usb_init(&usb);
    usb.devices[0].pid = 0x044f;
    usb.devices[0].serial[0] = '\0';
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_required_identity(&scanner, NULL);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_NO_DEVICE);
    ricoh_usb_scanner_destroy(&scanner);
}

static void test_exact_identity_requires_unique_or_required_serial(void)
{
    FakeUsb usb;
    RicohUsbScanner scanner;
    RicohTransportOps ops;

    fake_usb_init(&usb);
    usb.device_count = 2;
    usb.devices[1] = usb.devices[0];
    strcpy(usb.devices[1].serial, "OTHER01");
    usb.devices[1].present = 1;
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_required_identity(&scanner, NULL);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_NO_DEVICE);
    ricoh_usb_scanner_set_required_identity(&scanner, "ABC123");
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    assert(!strcmp(scanner.serial, "ABC123"));
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);

    fake_usb_init(&usb);
    assert(setenv("RICOH_USB_SERIAL", "ABC123", 1) == 0);
    assert(ricoh_usb_scanner_init_with_ops(&scanner, &fake_ops) ==
           RICOH_RESULT_OK);
    ricoh_usb_scanner_set_required_identity(&scanner, NULL);
    ops = ricoh_usb_scanner_ops(&scanner);
    assert(ops.open(ops.context) == RICOH_RESULT_OK);
    assert(!strcmp(scanner.serial, "ABC123"));
    ops.close(ops.context);
    ricoh_usb_scanner_destroy(&scanner);
    assert(unsetenv("RICOH_USB_SERIAL") == 0);
}

int main(void)
{
    test_libusb_errors_map_to_public_results();
    test_init_exposes_complete_transport_without_opening_device();
    test_reset_closes_defunct_handle_and_reclaims_same_identity();
    test_reset_reports_not_found_when_device_does_not_reappear();
    test_reset_reports_reclaim_failure();
    test_interrupted_bulk_with_cancel_is_cancelled();
    test_reset_continues_past_stale_vidpid_to_exact_serial();
    test_exact_identity_rejects_other_pid_and_empty_serial();
    test_exact_identity_requires_unique_or_required_serial();
    puts("ricoh USB scanner tests passed");
    return 0;
}
