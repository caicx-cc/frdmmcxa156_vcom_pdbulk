//---------------------------------------------------------------------------------------
// usb_device_pd_bulk.h
//
// Custom USB class driver for PD-Bulk interface.
// Provides:
//   - One Interrupt IN endpoint  (control / notification channel)
//   - One Bulk IN  endpoint      (data host <-- device)
//   - One Bulk OUT endpoint      (data host --> device)
//
// Based on mybulk (usb_device_my_bulk.h) by Carsten Groen.
//---------------------------------------------------------------------------------------

#ifndef _USB_DEVICE_PD_BULK_H_
#define _USB_DEVICE_PD_BULK_H_

#include "usb_device_class.h"

// ---------------------------------------------------------------------------
// Endpoint address constants  (defined in usb_device_pd_bulk_descriptor.h)
// ---------------------------------------------------------------------------
// Forward-declared here; the actual values come from the descriptor header.
// ---------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Events reported to the application callback
//-----------------------------------------------------------------------------
typedef enum _usb_device_pdbulk_event
{
    kUSB_DevicePdBulkEventCtrlSendDone = 0x01U,   /*!< Interrupt IN transfer complete   */
    kUSB_DevicePdBulkEventDataSendDone,            /*!< Bulk IN transfer complete         */
    kUSB_DevicePdBulkEventDataRecvDone,            /*!< Bulk OUT transfer complete        */
} usb_device_pdbulk_event_t;

//-----------------------------------------------------------------------------
// Single pipe descriptor (shared by all endpoint directions)
//-----------------------------------------------------------------------------
typedef struct _usb_device_pdbulk_pipe
{
    osa_mutex_handle_t mutex;
    uint32_t mutexBuffer[(OSA_MUTEX_HANDLE_SIZE + 3U) / 4U];
    uint8_t *pipeDataBuffer;  /*!< backup buffer pointer when stalled  */
    uint32_t  pipeDataLen;    /*!< backup buffer length  when stalled  */
    uint8_t   pipeStall;      /*!< 1 = endpoint is stalled             */
    uint8_t   ep;             /*!< endpoint number (address w/o dir)   */
    uint8_t   isBusy;         /*!< 1 = transfer in progress            */
} usb_device_pdbulk_pipe_t;

//-----------------------------------------------------------------------------
// Main device instance structure
//-----------------------------------------------------------------------------
typedef struct _usb_device_pdbulk_struct
{
    usb_device_handle                handle;           /*!< USB device handle                */
    usb_device_class_config_struct_t *configStruct;    /*!< Class config from composite init */
    usb_device_interface_struct_t    *interfaceHandle; /*!< Interface handle                 */

    usb_device_pdbulk_pipe_t ctrlIn;   /*!< Interrupt IN  – control channel  */
    usb_device_pdbulk_pipe_t dataIn;   /*!< Bulk IN       – data TX          */
    usb_device_pdbulk_pipe_t dataOut;  /*!< Bulk OUT      – data RX          */

    uint8_t configuration;    /*!< Current USB configuration value         */
    uint8_t interfaceNumber;  /*!< Interface number assigned by descriptor  */
    uint8_t alternate;        /*!< Current alternate setting                */
} usb_device_pdbulk_struct_t;


#if defined(__cplusplus)
extern "C" {
#endif

//-----------------------------------------------------------------------------
// API
//-----------------------------------------------------------------------------

/*!
 * @brief  Initialize the PD-Bulk USB class.
 *
 * @param  controllerId   Controller ID (kUSB_ControllerKhci0, etc.)
 * @param  config         Class configuration structure pointer.
 * @param  handle         Out: class handle.
 * @return kStatus_USB_Success or error code.
 */
extern usb_status_t USB_DevicePdBulkInit(uint8_t controllerId,
                                         usb_device_class_config_struct_t *config,
                                         class_handle_t *handle);

/*!
 * @brief  De-initialise the PD-Bulk USB class.
 *
 * @param  handle  Class handle returned by USB_DevicePdBulkInit().
 * @return kStatus_USB_Success or error code.
 */
extern usb_status_t USB_DevicePdBulkDeinit(class_handle_t handle);

/*!
 * @brief  Handle USB class events (called by the USB device stack).
 *
 * @param  handle  Class handle.
 * @param  event   Event type (usb_device_class_event_t).
 * @param  param   Event-specific parameter.
 * @return kStatus_USB_Success or error code.
 */
extern usb_status_t USB_DevicePdBulkEvent(void *handle, uint32_t event, void *param);

/*!
 * @brief  Send data on the Interrupt IN (control) endpoint.
 *
 * @param  handle  Class handle.
 * @param  ep      Endpoint address (PDBULK_CTRL_IN_EP).
 * @param  buffer  Data buffer.
 * @param  length  Number of bytes to send.
 * @return kStatus_USB_Success or error code.
 */
extern usb_status_t USB_DevicePdBulkSendCtrl(class_handle_t handle,
                                              uint8_t        ep,
                                              uint8_t       *buffer,
                                              uint32_t       length);

/*!
 * @brief  Send data on the Bulk IN (data TX) endpoint.
 *
 * @param  handle  Class handle.
 * @param  ep      Endpoint address (PDBULK_DATA_IN_EP).
 * @param  buffer  Data buffer.
 * @param  length  Number of bytes to send.
 * @return kStatus_USB_Success or error code.
 */
extern usb_status_t USB_DevicePdBulkSendData(class_handle_t handle,
                                              uint8_t        ep,
                                              uint8_t       *buffer,
                                              uint32_t       length);

/*!
 * @brief  Prime the Bulk OUT (data RX) endpoint to receive data from the host.
 *
 * @param  handle  Class handle.
 * @param  ep      Endpoint address (PDBULK_DATA_OUT_EP).
 * @param  buffer  Receive buffer.
 * @param  length  Buffer size.
 * @return kStatus_USB_Success or error code.
 */
extern usb_status_t USB_DevicePdBulkRecvData(class_handle_t handle,
                                              uint8_t        ep,
                                              uint8_t       *buffer,
                                              uint32_t       length);

#if defined(__cplusplus)
}
#endif

#endif /* _USB_DEVICE_PD_BULK_H_ */
