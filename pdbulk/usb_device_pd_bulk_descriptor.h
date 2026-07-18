//---------------------------------------------------------------------------------------
// usb_device_pd_bulk_descriptor.h
//
// Endpoint numbers, packet sizes, interface/configuration constants for the
// PD-Bulk custom USB interface that replaces the VCOM_2 slot.
//
// Endpoint layout (arranged contiguous without gaps):
//   VCOM1:  EP1 (INT-IN  CIC)  EP2 IN (BULK-IN  DIC)  EP2 OUT (BULK-OUT DIC)
//   pdbulk: EP3 (INT-IN ctrl)  EP4 IN (BULK-IN data)  EP4 OUT (BULK-OUT data)
//
// Bulk IN and Bulk OUT share the same EP number (EP2 for VCOM1, EP4 for pdbulk)
// with opposite direction bits (0x80 vs 0x00), matching the classic CDC DIC design.
// Only 4 logical/physical EP numbers are consumed (EP1 to EP4).
// USB_DEVICE_CONFIG_ENDPOINTS can be set to 5 (EP0 to EP4).
//---------------------------------------------------------------------------------------

#ifndef _USB_DEVICE_PD_BULK_DESCRIPTOR_H_
#define _USB_DEVICE_PD_BULK_DESCRIPTOR_H_

// ---------------------------------------------------------------------------
// Interface index in the composite device.
// pdbulk replaces the two VCOM_2 interfaces (CIC=2, DIC=3) with a single
// vendor-specific interface at index 2.  USB_INTERFACE_COUNT becomes 3.
// ---------------------------------------------------------------------------
#define PDBULK_INTERFACE_INDEX           (2U)
#define PDBULK_INTERFACE_ALTERNATE_0     (0U)
#define PDBULK_INTERFACE_ALTERNATE_COUNT (1U)

// ---------------------------------------------------------------------------
// Endpoint numbers
// EP3 = Interrupt IN control channel  (address 0x83)
// EP4 = Bulk IN  data TX              (address 0x84)
// EP4 = Bulk OUT data RX              (address 0x04)  ← shared number, opposite dir
// ---------------------------------------------------------------------------
#define PDBULK_CTRL_IN_EP   (3U)   /* Interrupt IN  – control / notification */
#define PDBULK_DATA_IN_EP   (4U)   /* Bulk IN  – data device → host  (0x84)  */
#define PDBULK_DATA_OUT_EP  (4U)   /* Bulk OUT – data host  → device (0x04)  */

// ---------------------------------------------------------------------------
// Endpoint counts
// 3 logical endpoints, but only 2 EP numbers (3 and 4) are consumed.
// ---------------------------------------------------------------------------
#define PDBULK_ENDPOINT_COUNT   (3U)   /* 1 INT-IN + 1 BULK-IN + 1 BULK-OUT */

// ---------------------------------------------------------------------------
// Packet sizes
// ---------------------------------------------------------------------------
#define PDBULK_FS_CTRL_IN_PACKET_SIZE   (16U)
#define PDBULK_HS_CTRL_IN_PACKET_SIZE   (16U)
#define PDBULK_FS_CTRL_IN_INTERVAL      (0x08U)  /* polling interval in frames (FS) */
#define PDBULK_HS_CTRL_IN_INTERVAL      (0x07U)  /* 2^(7-1) = 8 ms (HS)            */

#define PDBULK_FS_BULK_PACKET_SIZE      (64U)
#define PDBULK_HS_BULK_PACKET_SIZE      (512U)

// ---------------------------------------------------------------------------
// Interface class / subclass / protocol
// Vendor-specific class (0xFF) so the host uses a WinUSB / libusb driver.
// ---------------------------------------------------------------------------
#define PDBULK_CLASS        (0xFFU)
#define PDBULK_SUBCLASS     (0x00U)
#define PDBULK_PROTOCOL     (0x00U)

// ---------------------------------------------------------------------------
// Configuration / string index
// ---------------------------------------------------------------------------
#define PDBULK_CONFIGURATION_COUNT  (1U)
#define PDBULK_CONFIGURE_INDEX      (1U)   /* same as USB_COMPOSITE_CONFIGURE_INDEX */
#define PDBULK_INTERFACE_STRING_IDX (0x00U)


usb_status_t USB_DevicePdBulkSetSpeed(usb_device_handle handle, uint8_t speed);

#endif /* _USB_DEVICE_PD_BULK_DESCRIPTOR_H_ */
