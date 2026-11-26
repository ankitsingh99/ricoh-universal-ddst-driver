#ifndef RICOH_USB_SCANNER_H
#define RICOH_USB_SCANNER_H

#include <sys/types.h>

#include "ricoh_scanner.h"

typedef struct {
    int (*init)(void **context);
    void (*exit)(void *context);
    ssize_t (*get_device_list)(void *context, void ***list);
    void (*free_device_list)(void **list, int unref_devices);
    int (*get_device_descriptor)(void *device, uint16_t *vendor,
                                 uint16_t *product, uint8_t *serial_index);
    int (*open)(void *device, void **handle);
    void (*close)(void *handle);
    int (*get_serial)(void *handle, uint8_t serial_index, char *serial,
                      size_t serial_size);
    int (*set_auto_detach)(void *handle, int enable);
    int (*claim)(void *handle, int interface_number);
    int (*release)(void *handle, int interface_number);
    int (*bulk_transfer)(void *handle, unsigned char endpoint, uint8_t *data,
                         int length, int *transferred, unsigned timeout_ms);
    int (*clear_halt)(void *handle, unsigned char endpoint);
    int (*reset)(void *handle);
} RicohUsbOps;

typedef struct {
    void *usb_context;
    void *device_handle;
    int interface_claimed;
    int handle_defunct;
    uint16_t product_id;
    char serial[256];
    int has_identity;
    const RicohUsbOps *ops;
    int (*should_cancel)(void *context);
    void *cancel_context;
    int require_exact_identity;
} RicohUsbScanner;

const RicohUsbOps *ricoh_usb_libusb_ops(void);
RicohResultCode ricoh_usb_scanner_init(RicohUsbScanner *scanner);
RicohResultCode ricoh_usb_scanner_init_with_ops(RicohUsbScanner *scanner,
                                                const RicohUsbOps *ops);
void ricoh_usb_scanner_set_required_serial(RicohUsbScanner *scanner,
                                           const char *serial);
void ricoh_usb_scanner_set_required_identity(RicohUsbScanner *scanner,
                                             const char *required_serial);
void ricoh_usb_scanner_set_cancel(RicohUsbScanner *scanner,
                                  int (*should_cancel)(void *context),
                                  void *context);
void ricoh_usb_scanner_destroy(RicohUsbScanner *scanner);
RicohTransportOps ricoh_usb_scanner_ops(RicohUsbScanner *scanner);
RicohResultCode ricoh_usb_result(int libusb_result);
RicohResultCode ricoh_usb_transfer_result(int libusb_result, int cancelled);

#endif
