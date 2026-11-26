#include "ricoh_usb_scanner.h"

#include <libusb-1.0/libusb.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define RICOH_USB_VENDOR_ID 0x05ca
#define RICOH_SCAN_INTERFACE 1
#define RICOH_SCAN_EP_OUT 0x02
#define RICOH_SCAN_EP_IN 0x82

static const uint16_t supported_products[] = {
    0x044f, /* SP 210SU / SP 211SU / SP 212SU / SP 213SU */
    0x042c, /* Aficio SP 100SU */
    0x0448, /* Aficio SP 111SU / SP 112SU */
};

RicohResultCode ricoh_usb_result(int result)
{
    switch (result) {
    case LIBUSB_SUCCESS:
        return RICOH_RESULT_OK;
    case LIBUSB_ERROR_ACCESS:
        return RICOH_RESULT_ACCESS_DENIED;
    case LIBUSB_ERROR_BUSY:
        return RICOH_RESULT_BUSY;
    case LIBUSB_ERROR_NO_DEVICE:
        return RICOH_RESULT_DEVICE_GONE;
    case LIBUSB_ERROR_NOT_FOUND:
        return RICOH_RESULT_NO_DEVICE;
    case LIBUSB_ERROR_TIMEOUT:
        return RICOH_RESULT_TIMEOUT;
    case LIBUSB_ERROR_OVERFLOW:
        return RICOH_RESULT_OVERFLOW;
    default:
        return RICOH_RESULT_PROTOCOL;
    }
}

RicohResultCode ricoh_usb_transfer_result(int libusb_result, int cancelled)
{
    if (libusb_result == LIBUSB_ERROR_INTERRUPTED && cancelled)
        return RICOH_RESULT_CANCELLED;
    return ricoh_usb_result(libusb_result);
}

static int supported_product(uint16_t product)
{
    for (size_t i = 0;
         i < sizeof(supported_products) / sizeof(supported_products[0]);
         i++)
        if (supported_products[i] == product)
            return 1;
    return 0;
}

static int libusb_init_op(void **context)
{
    libusb_context *usb_context = NULL;
    int result = libusb_init(&usb_context);

    if (result != LIBUSB_SUCCESS)
        return result;
    *context = usb_context;
    return 0;
}

static void libusb_exit_op(void *context)
{
    if (context)
        libusb_exit(context);
}

static ssize_t libusb_get_device_list_op(void *context, void ***list)
{
    return libusb_get_device_list(context, (libusb_device ***)list);
}

static void libusb_free_device_list_op(void **list, int unref_devices)
{
    libusb_free_device_list((libusb_device **)list, unref_devices);
}

static int libusb_get_device_descriptor_op(void *device, uint16_t *vendor,
                                           uint16_t *product,
                                           uint8_t *serial_index)
{
    struct libusb_device_descriptor descriptor;
    int result = libusb_get_device_descriptor(device, &descriptor);

    if (result != 0)
        return result;
    *vendor = descriptor.idVendor;
    *product = descriptor.idProduct;
    *serial_index = descriptor.iSerialNumber;
    return 0;
}

static int libusb_open_op(void *device, void **handle)
{
    libusb_device_handle *usb_handle = NULL;
    int result = libusb_open(device, &usb_handle);

    if (result != LIBUSB_SUCCESS)
        return result;
    *handle = usb_handle;
    return 0;
}

static void libusb_close_op(void *handle)
{
    if (handle)
        libusb_close(handle);
}

static int libusb_get_serial_op(void *handle, uint8_t serial_index,
                                char *serial, size_t serial_size)
{
    int length;

    if (!serial_index || serial_size == 0)
        return LIBUSB_ERROR_NOT_FOUND;
    length = libusb_get_string_descriptor_ascii(
        handle, serial_index, (unsigned char *)serial,
        (int)serial_size - 1);
    if (length < 0)
        return length;
    serial[length] = '\0';
    return length;
}

static int libusb_set_auto_detach_op(void *handle, int enable)
{
    return libusb_set_auto_detach_kernel_driver(handle, enable);
}

static int libusb_claim_op(void *handle, int interface_number)
{
    return libusb_claim_interface(handle, interface_number);
}

static int libusb_release_op(void *handle, int interface_number)
{
    return libusb_release_interface(handle, interface_number);
}

static int libusb_bulk_op(void *handle, unsigned char endpoint, uint8_t *data,
                          int length, int *transferred, unsigned timeout_ms)
{
    return libusb_bulk_transfer(handle, endpoint, data, length, transferred,
                                timeout_ms);
}

static int libusb_clear_halt_op(void *handle, unsigned char endpoint)
{
    return libusb_clear_halt(handle, endpoint);
}

static int libusb_reset_op(void *handle)
{
    return libusb_reset_device(handle);
}

static const RicohUsbOps libusb_ops = {
    libusb_init_op,
    libusb_exit_op,
    libusb_get_device_list_op,
    libusb_free_device_list_op,
    libusb_get_device_descriptor_op,
    libusb_open_op,
    libusb_close_op,
    libusb_get_serial_op,
    libusb_set_auto_detach_op,
    libusb_claim_op,
    libusb_release_op,
    libusb_bulk_op,
    libusb_clear_halt_op,
    libusb_reset_op,
};

const RicohUsbOps *ricoh_usb_libusb_ops(void)
{
    return &libusb_ops;
}

static int cancelled(const RicohUsbScanner *scanner)
{
    return scanner && scanner->should_cancel &&
           scanner->should_cancel(scanner->cancel_context);
}

static void forget_handle(RicohUsbScanner *scanner, int release)
{
    void *handle = scanner->device_handle;

    if (!handle)
        return;
    if (release && scanner->interface_claimed && !scanner->handle_defunct &&
        scanner->ops->release)
        (void)scanner->ops->release(handle, RICOH_SCAN_INTERFACE);
    scanner->ops->close(handle);
    scanner->device_handle = NULL;
    scanner->interface_claimed = 0;
    scanner->handle_defunct = 0;
}

static int serial_matches(const RicohUsbScanner *scanner, const char *serial)
{
    if (!scanner->has_identity || !scanner->serial[0])
        return 1;
    return serial && !strcmp(serial, scanner->serial);
}

static int product_allowed(const RicohUsbScanner *scanner, uint16_t vendor,
                           uint16_t product)
{
    if (vendor != RICOH_USB_VENDOR_ID)
        return 0;
    if (scanner->require_exact_identity)
        return product == 0x044f;
    return supported_product(product);
}

static int identity_allowed(const RicohUsbScanner *scanner, uint16_t vendor,
                            uint16_t product, const char *serial)
{
    if (!product_allowed(scanner, vendor, product))
        return 0;
    if (scanner->require_exact_identity && (!serial || !serial[0]))
        return 0;
    return serial_matches(scanner, serial);
}

static int count_exact_identities(RicohUsbScanner *scanner, void **devices,
                                  ssize_t count)
{
    int matches = 0;

    for (ssize_t i = 0; i < count; i++) {
        uint16_t vendor = 0;
        uint16_t product = 0;
        uint8_t serial_index = 0;
        void *handle = NULL;
        char serial[256];

        if (scanner->ops->get_device_descriptor(devices[i], &vendor,
                                                &product, &serial_index) != 0 ||
            !product_allowed(scanner, vendor, product))
            continue;
        if (scanner->ops->open(devices[i], &handle) != 0)
            continue;
        memset(serial, 0, sizeof(serial));
        if (scanner->ops->get_serial(handle, serial_index, serial,
                                     sizeof(serial)) < 0)
            serial[0] = '\0';
        scanner->ops->close(handle);
        if (serial[0] && identity_allowed(scanner, vendor, product, serial))
            matches++;
    }
    return matches;
}

static RicohResultCode open_matching_device(RicohUsbScanner *scanner)
{
    void **devices = NULL;
    ssize_t count;
    RicohResultCode result = RICOH_RESULT_NO_DEVICE;

    if (!scanner || !scanner->ops || !scanner->usb_context ||
        scanner->device_handle)
        return RICOH_RESULT_INVALID_ARGUMENT;
    count = scanner->ops->get_device_list(scanner->usb_context, &devices);
    if (count < 0)
        return ricoh_usb_result((int)count);
    if (scanner->require_exact_identity && !scanner->has_identity &&
        count_exact_identities(scanner, devices, count) != 1) {
        scanner->ops->free_device_list(devices, 1);
        return RICOH_RESULT_NO_DEVICE;
    }
    for (ssize_t i = 0; i < count; i++) {
        uint16_t vendor = 0;
        uint16_t product = 0;
        uint8_t serial_index = 0;
        void *handle = NULL;
        char serial[256];
        int usb_result;

        if (scanner->ops->get_device_descriptor(devices[i], &vendor,
                                                &product, &serial_index) != 0 ||
            !product_allowed(scanner, vendor, product))
            continue;
        usb_result = scanner->ops->open(devices[i], &handle);
        if (usb_result != 0) {
            result = ricoh_usb_result(usb_result);
            continue;
        }
        memset(serial, 0, sizeof(serial));
        if (scanner->ops->get_serial(handle, serial_index, serial,
                                     sizeof(serial)) < 0)
            serial[0] = '\0';
        if (!identity_allowed(scanner, vendor, product, serial)) {
            scanner->ops->close(handle);
            continue;
        }
        if (scanner->ops->set_auto_detach)
            (void)scanner->ops->set_auto_detach(handle, 1);
        usb_result = scanner->ops->claim(handle, RICOH_SCAN_INTERFACE);
        if (usb_result != 0) {
            scanner->ops->close(handle);
            result = ricoh_usb_result(usb_result);
            continue;
        }
        scanner->device_handle = handle;
        scanner->interface_claimed = 1;
        scanner->handle_defunct = 0;
        scanner->product_id = product;
        if (serial[0]) {
            memcpy(scanner->serial, serial, sizeof(scanner->serial));
            scanner->serial[sizeof(scanner->serial) - 1] = '\0';
            scanner->has_identity = 1;
        }
        result = RICOH_RESULT_OK;
        break;
    }
    scanner->ops->free_device_list(devices, 1);
    return result;
}

static RicohResultCode usb_open(void *context)
{
    return open_matching_device(context);
}

static void usb_close(void *context)
{
    RicohUsbScanner *scanner = context;

    if (!scanner)
        return;
    forget_handle(scanner, 1);
}

static RicohTransfer usb_transfer(RicohUsbScanner *scanner, unsigned char endpoint,
                                  uint8_t *data, size_t length,
                                  unsigned timeout_ms)
{
    RicohTransfer transfer = { RICOH_RESULT_INVALID_ARGUMENT, 0, 0 };
    int transferred = 0;
    int usb_result;

    if (!scanner || scanner->handle_defunct || !scanner->device_handle ||
        !data || length > INT32_MAX)
        return transfer;
    usb_result = scanner->ops->bulk_transfer(
        scanner->device_handle, endpoint, data, (int)length, &transferred,
        timeout_ms);
    if (usb_result == LIBUSB_ERROR_TIMEOUT && transferred > 0)
        usb_result = LIBUSB_SUCCESS;
    transfer.code = ricoh_usb_transfer_result(usb_result, cancelled(scanner));
    if (transfer.code != RICOH_RESULT_OK && cancelled(scanner))
        transfer.code = RICOH_RESULT_CANCELLED;
    transfer.bytes = transferred > 0 ? (size_t)transferred : 0;
    transfer.system_code = usb_result;
    return transfer;
}

static RicohTransfer usb_write(void *context, const uint8_t *data,
                               size_t length, unsigned timeout_ms)
{
    return usb_transfer(context, RICOH_SCAN_EP_OUT, (uint8_t *)data, length,
                        timeout_ms);
}

static RicohTransfer usb_read(void *context, uint8_t *data, size_t length,
                              unsigned timeout_ms)
{
    return usb_transfer(context, RICOH_SCAN_EP_IN, data, length, timeout_ms);
}

static RicohResultCode usb_clear_halts(void *context)
{
    RicohUsbScanner *scanner = context;
    int output_result;
    int input_result;

    if (!scanner || scanner->handle_defunct || !scanner->device_handle)
        return RICOH_RESULT_DEVICE_GONE;
    output_result =
        scanner->ops->clear_halt(scanner->device_handle, RICOH_SCAN_EP_OUT);
    input_result =
        scanner->ops->clear_halt(scanner->device_handle, RICOH_SCAN_EP_IN);
    if (output_result != 0)
        return ricoh_usb_result(output_result);
    return ricoh_usb_result(input_result);
}

static RicohResultCode usb_reset(void *context)
{
    RicohUsbScanner *scanner = context;
    int reset_result = 0;

    if (!scanner || !scanner->ops)
        return RICOH_RESULT_INVALID_ARGUMENT;
    if (!scanner->device_handle)
        return RICOH_RESULT_DEVICE_GONE;
    if (scanner->ops->reset)
        reset_result = scanner->ops->reset(scanner->device_handle);
    scanner->handle_defunct = 1;
    scanner->interface_claimed = 0;
    forget_handle(scanner, 0);
    if (!scanner->has_identity && reset_result != 0)
        return ricoh_usb_result(reset_result);
    return open_matching_device(scanner);
}

static void usb_sleep(void *context, unsigned milliseconds)
{
    (void)context;
    usleep(milliseconds * 1000U);
}

RicohResultCode ricoh_usb_scanner_init_with_ops(RicohUsbScanner *scanner,
                                                const RicohUsbOps *ops)
{
    void *context = NULL;
    int result;

    if (!scanner || !ops || !ops->init || !ops->exit ||
        !ops->get_device_list || !ops->free_device_list ||
        !ops->get_device_descriptor || !ops->open || !ops->close ||
        !ops->claim || !ops->bulk_transfer)
        return RICOH_RESULT_INVALID_ARGUMENT;
    memset(scanner, 0, sizeof(*scanner));
    scanner->ops = ops;
    result = ops->init(&context);
    if (result != 0)
        return ricoh_usb_result(result);
    scanner->usb_context = context;
    return RICOH_RESULT_OK;
}

RicohResultCode ricoh_usb_scanner_init(RicohUsbScanner *scanner)
{
    return ricoh_usb_scanner_init_with_ops(scanner, ricoh_usb_libusb_ops());
}

void ricoh_usb_scanner_set_required_serial(RicohUsbScanner *scanner,
                                           const char *serial)
{
    if (!scanner)
        return;
    memset(scanner->serial, 0, sizeof(scanner->serial));
    scanner->has_identity = 0;
    if (serial && serial[0]) {
        memcpy(scanner->serial, serial, strnlen(serial, sizeof(scanner->serial) - 1));
        scanner->has_identity = 1;
    }
}

void ricoh_usb_scanner_set_required_identity(RicohUsbScanner *scanner,
                                             const char *required_serial)
{
    const char *serial = required_serial;

    if (!scanner)
        return;
    if (!serial || !serial[0])
        serial = getenv("RICOH_USB_SERIAL");
    ricoh_usb_scanner_set_required_serial(scanner, serial);
    scanner->require_exact_identity = 1;
}

void ricoh_usb_scanner_set_cancel(RicohUsbScanner *scanner,
                                  int (*should_cancel)(void *context),
                                  void *context)
{
    if (!scanner)
        return;
    scanner->should_cancel = should_cancel;
    scanner->cancel_context = context;
}

void ricoh_usb_scanner_destroy(RicohUsbScanner *scanner)
{
    if (!scanner)
        return;
    usb_close(scanner);
    if (scanner->ops && scanner->usb_context)
        scanner->ops->exit(scanner->usb_context);
    memset(scanner, 0, sizeof(*scanner));
}

RicohTransportOps ricoh_usb_scanner_ops(RicohUsbScanner *scanner)
{
    RicohTransportOps ops;

    memset(&ops, 0, sizeof(ops));
    ops.context = scanner;
    ops.open = usb_open;
    ops.close = usb_close;
    ops.write = usb_write;
    ops.read = usb_read;
    ops.clear_halts = usb_clear_halts;
    ops.reset = usb_reset;
    ops.sleep_ms = usb_sleep;
    return ops;
}
