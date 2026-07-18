//---------------------------------------------------------------------------------------
// usb_device_pd_bulk_descriptor.c
//
// Endpoint / interface / class descriptor data for the PD-Bulk custom USB interface.
// Also provides USB_DevicePdBulkSetSpeed() to update packet sizes when the device
// negotiates HS vs. FS.
//
// Based on mybulk/usb_device_descriptor.c by Carsten Groen.
//---------------------------------------------------------------------------------------

#include "usb.h"
#include "usb_device.h"
#include "usb_device_config.h"
#include "usb_device_class.h"

#include "usb_device_pd_bulk_descriptor.h"
#include "usb_device_pd_bulk.h"

/*******************************************************************************
 * Endpoint descriptors (used by the class driver to open / close EPs)
 ******************************************************************************/

/* Interrupt IN – control / notification */
/* Bulk IN  – data device → host        */
/* Bulk OUT – data host  → device       */
usb_device_endpoint_struct_t g_pdBulkEndpoints[PDBULK_ENDPOINT_COUNT] = {
    {
        PDBULK_CTRL_IN_EP | (USB_IN << 7U),  /* bEndpointAddress */
        USB_ENDPOINT_INTERRUPT,               /* bmAttributes     */
        PDBULK_FS_CTRL_IN_PACKET_SIZE,        /* wMaxPacketSize   */
        PDBULK_FS_CTRL_IN_INTERVAL,           /* bInterval        */
    },
    {
        PDBULK_DATA_IN_EP | (USB_IN << 7U),   /* bEndpointAddress */
        USB_ENDPOINT_BULK,                    /* bmAttributes     */
        PDBULK_FS_BULK_PACKET_SIZE,           /* wMaxPacketSize   */
        0U,                                   /* bInterval        */
    },
    {
        PDBULK_DATA_OUT_EP | (USB_OUT << 7U), /* bEndpointAddress */
        USB_ENDPOINT_BULK,                    /* bmAttributes     */
        PDBULK_FS_BULK_PACKET_SIZE,           /* wMaxPacketSize   */
        0U,                                   /* bInterval        */
    },
};

/*******************************************************************************
 * Interface descriptors
 ******************************************************************************/

usb_device_interface_struct_t g_pdBulkInterface[] = {
    {
        PDBULK_INTERFACE_ALTERNATE_0,             /* alternateSetting */
        {
            PDBULK_ENDPOINT_COUNT,                /* count     */
            g_pdBulkEndpoints,                    /* endpoint  */
        },
        NULL                                      /* classSpecific */
    }
};

usb_device_interfaces_struct_t g_pdBulkInterfaces[1] = {
    {
        PDBULK_CLASS,                             /* classCode      */
        PDBULK_SUBCLASS,                          /* subclassCode   */
        PDBULK_PROTOCOL,                          /* protocolCode   */
        PDBULK_INTERFACE_INDEX,                   /* interfaceNumber*/
        g_pdBulkInterface,                        /* interface list */
        sizeof(g_pdBulkInterface) / sizeof(usb_device_interface_struct_t),
    },
};

usb_device_interface_list_t g_pdBulkInterfaceList[PDBULK_CONFIGURATION_COUNT] = {
    {
        1U,                  /* Number of interfaces */
        g_pdBulkInterfaces,
    },
};

/*******************************************************************************
 * Class-level descriptor
 ******************************************************************************/

usb_device_class_struct_t g_UsbDevicePdBulkConfig = {
    g_pdBulkInterfaceList,
    kUSB_DeviceClassTypePdBulk,
    PDBULK_CONFIGURATION_COUNT,
};

/*******************************************************************************
 * USB_DevicePdBulkSetSpeed
 *
 * Called from the composite USB_DeviceSetSpeed() to update endpoint packet sizes
 * and intervals after the USB speed has been determined.
 ******************************************************************************/
usb_status_t USB_DevicePdBulkSetSpeed(usb_device_handle handle, uint8_t speed)
{
    (void)handle; /* not used – kept for API symmetry */

    if (USB_SPEED_HIGH == speed)
    {
        /* Interrupt IN – control */
        g_pdBulkEndpoints[0].maxPacketSize = PDBULK_HS_CTRL_IN_PACKET_SIZE;
        g_pdBulkEndpoints[0].interval      = PDBULK_HS_CTRL_IN_INTERVAL;
        /* Bulk IN */
        g_pdBulkEndpoints[1].maxPacketSize = PDBULK_HS_BULK_PACKET_SIZE;
        /* Bulk OUT */
        g_pdBulkEndpoints[2].maxPacketSize = PDBULK_HS_BULK_PACKET_SIZE;
    }
    else
    {
        /* Interrupt IN – control */
        g_pdBulkEndpoints[0].maxPacketSize = PDBULK_FS_CTRL_IN_PACKET_SIZE;
        g_pdBulkEndpoints[0].interval      = PDBULK_FS_CTRL_IN_INTERVAL;
        /* Bulk IN */
        g_pdBulkEndpoints[1].maxPacketSize = PDBULK_FS_BULK_PACKET_SIZE;
        /* Bulk OUT */
        g_pdBulkEndpoints[2].maxPacketSize = PDBULK_FS_BULK_PACKET_SIZE;
    }

    return kStatus_USB_Success;
}
