//---------------------------------------------------------------------------------------
// pd_bulk_app.h
//
// Application-level header for the PD-Bulk interface.
// Declares the three functions referenced by composite.c/h.
//---------------------------------------------------------------------------------------

#ifndef _PD_BULK_APP_H_
#define _PD_BULK_APP_H_

#include "usb_device_class.h"

/* Forward declaration – composite.h includes this after defining the struct. */
struct _usb_device_composite_struct;

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @brief Class callback invoked by the USB device stack for pdbulk events.
 *        Handles transfer-complete events for all three endpoints.
 */
usb_status_t USB_DevicePdBulkCallback(class_handle_t handle, uint32_t event, void *param);

/*!
 * @brief Called by composite.c when the device receives SetConfiguration.
 *        Primes the Bulk OUT endpoint to start receiving from the host.
 */
usb_status_t USB_DevicePdBulkSetConfigure(class_handle_t handle, uint8_t configure);

/*!
 * @brief Stores the composite device pointer and primes the OUT endpoint.
 *        Called once during USB_DeviceApplicationInit.
 */
usb_status_t USB_DevicePdBulkAppInit(struct _usb_device_composite_struct *deviceComposite);

#ifdef __cplusplus
}
#endif

#endif /* _PD_BULK_APP_H_ */
