//---------------------------------------------------------------------------------------
// pd_bulk_app.c
//
// Application-level glue for the PD-Bulk custom USB interface.
//
// Responsibilities:
//   - Implement USB_DevicePdBulkCallback() – called by the USB class driver when
//     any of the three endpoints completes a transfer.
//   - Implement USB_DevicePdBulkSetConfigure() – called by composite.c on
//     SetConfiguration to prime the Bulk OUT receive endpoint.
//   - Implement USB_DevicePdBulkAppInit() – called once at startup.
//
// Replace the stub bodies below with your real application logic.
//---------------------------------------------------------------------------------------

#include "usb.h"
#include "usb_device.h"
#include "usb_device_config.h"
#include "usb_device_class.h"

#include "usb_device_pd_bulk_descriptor.h"
#include "usb_device_pd_bulk.h"
#include "pd_bulk_app.h"
#include "usb_device_descriptor.h"
#include "composite.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Receive buffer size – one max FS Bulk packet */
#define PD_BULK_RECV_BUF_SIZE   (PDBULK_FS_BULK_PACKET_SIZE)

/*******************************************************************************
 * Module-private state
 ******************************************************************************/

static usb_device_composite_struct_t *s_deviceComposite;

/* Receive buffer: receives data from the host on Bulk OUT (EP6 OUT). */
USB_DMA_NONINIT_DATA_ALIGN(USB_DATA_ALIGN_SIZE)
static uint8_t s_recvBuf[PD_BULK_RECV_BUF_SIZE];

/*******************************************************************************
 * USB_DevicePdBulkCallback
 *
 * Invoked by the USB device stack (via the class driver) when a transfer
 * completes on one of the three pdbulk endpoints.
 ******************************************************************************/
usb_status_t USB_DevicePdBulkCallback(class_handle_t handle, uint32_t event, void *param)
{
    usb_device_endpoint_callback_message_struct_t *message =
        (usb_device_endpoint_callback_message_struct_t *)param;
    usb_status_t error = kStatus_USB_Error;

    switch ((usb_device_pdbulk_event_t)event)
    {
        /*------------------------------------------------------------------*/
        case kUSB_DevicePdBulkEventCtrlSendDone:
            /* Interrupt IN transfer complete – host received our control/notification data. */
            /* TODO: signal your application that the notification was sent. */
            error = kStatus_USB_Success;
            break;

        /*------------------------------------------------------------------*/
        case kUSB_DevicePdBulkEventDataSendDone:
            /* Bulk IN transfer complete – host received our data payload. */
            /* TODO: send the next chunk if there is more data pending. */
            error = kStatus_USB_Success;
            break;

        /*------------------------------------------------------------------*/
        case kUSB_DevicePdBulkEventDataRecvDone:
            /* Bulk OUT transfer complete – we received data from the host. */
            if ((NULL != message) &&
                (USB_UNINITIALIZED_VAL_32 != message->length) &&
                (0U < message->length))
            {
                /* TODO: process message->buffer[0 .. message->length-1]. */
                (void)message->length;
            }

            /* Re-prime the OUT endpoint for the next incoming transfer. */
            error = USB_DevicePdBulkRecvData(handle,
                                             PDBULK_DATA_OUT_EP,
                                             s_recvBuf,
                                             PD_BULK_RECV_BUF_SIZE);
            break;

        /*------------------------------------------------------------------*/
        default:
            break;
    }

    return error;
}

/*******************************************************************************
 * USB_DevicePdBulkSetConfigure
 *
 * Called by composite.c when the host selects a configuration.
 * Primes the Bulk OUT endpoint so the device is ready to receive.
 ******************************************************************************/
usb_status_t USB_DevicePdBulkSetConfigure(class_handle_t handle, uint8_t configure)
{
    if (USB_COMPOSITE_CONFIGURE_INDEX != configure)
    {
        return kStatus_USB_Success; /* nothing to do for configuration 0 */
    }

    /* Prime the Bulk OUT (data RX) endpoint */
    return USB_DevicePdBulkRecvData(handle,
                                    PDBULK_DATA_OUT_EP,
                                    s_recvBuf,
                                    PD_BULK_RECV_BUF_SIZE);
}

/*******************************************************************************
 * USB_DevicePdBulkAppInit
 *
 * Called once during USB_DeviceApplicationInit.
 ******************************************************************************/
usb_status_t USB_DevicePdBulkAppInit(usb_device_composite_struct_t *deviceComposite)
{
    s_deviceComposite = deviceComposite;
    return kStatus_USB_Success;
}
