//---------------------------------------------------------------------------------------
// usb_device_pd_bulk.c
//
// PD-Bulk custom USB class driver.
//
// Three endpoints:
//   ctrlIn  – Interrupt IN  (control / notification channel)
//   dataIn  – Bulk IN       (data device → host)
//   dataOut – Bulk OUT      (data host  → device)
//
// Based on mybulk/usb_device_my_bulk.c by Carsten Groen.
//---------------------------------------------------------------------------------------

#include "usb.h"
#include "usb_device.h"
#include "usb_device_config.h"
#include "usb_device_class.h"

#include "usb_device_pd_bulk_descriptor.h"
#include "usb_device_pd_bulk.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! Maximum number of concurrently active PD-Bulk instances.
 *  One is enough for a composite device; raise if needed. */
#define PDBULK_INSTANCE_COUNT (1U)

/*******************************************************************************
 * Static storage for class instances
 ******************************************************************************/

static usb_device_pdbulk_struct_t s_pdBulkInstances[PDBULK_INSTANCE_COUNT];

/*******************************************************************************
 * Forward declarations (internal helpers)
 ******************************************************************************/

static usb_status_t USB_DevicePdBulkAllocateHandle(usb_device_pdbulk_struct_t **handle);
static usb_status_t USB_DevicePdBulkFreeHandle(usb_device_pdbulk_struct_t *handle);
static usb_status_t USB_DevicePdBulkEndpointsInit(usb_device_pdbulk_struct_t *handle);
static usb_status_t USB_DevicePdBulkEndpointsDeinit(usb_device_pdbulk_struct_t *handle);
static usb_status_t USB_DevicePdBulkCtrlInCallback(usb_device_handle handle,
                                                    usb_device_endpoint_callback_message_struct_t *message,
                                                    void *callbackParam);
static usb_status_t USB_DevicePdBulkDataInCallback(usb_device_handle handle,
                                                    usb_device_endpoint_callback_message_struct_t *message,
                                                    void *callbackParam);
static usb_status_t USB_DevicePdBulkDataOutCallback(usb_device_handle handle,
                                                     usb_device_endpoint_callback_message_struct_t *message,
                                                     void *callbackParam);

/*******************************************************************************
 * Internal helpers
 ******************************************************************************/

/*---------------------------------------------------------------------------*/
static usb_status_t USB_DevicePdBulkAllocateHandle(usb_device_pdbulk_struct_t **handle)
{
    uint32_t i;
    for (i = 0U; i < PDBULK_INSTANCE_COUNT; i++)
    {
        if (0U == s_pdBulkInstances[i].configuration)
        {
            s_pdBulkInstances[i].configuration = 0xFFU; /* mark as taken */
            *handle = &s_pdBulkInstances[i];
            return kStatus_USB_Success;
        }
    }
    return kStatus_USB_Busy;
}

/*---------------------------------------------------------------------------*/
static usb_status_t USB_DevicePdBulkFreeHandle(usb_device_pdbulk_struct_t *handle)
{
    handle->configuration = 0U;
    handle->handle = NULL;
    handle->configStruct = NULL;
    handle->interfaceHandle = NULL;
    return kStatus_USB_Success;
}

/*---------------------------------------------------------------------------*/
/* Open all three endpoints. */
static usb_status_t USB_DevicePdBulkEndpointsInit(usb_device_pdbulk_struct_t *handle)
{
    usb_device_interface_list_t *interfaceList;
    usb_device_interface_struct_t *interface = NULL;
    usb_status_t error = kStatus_USB_Error;
    uint32_t count;
    uint32_t index;

    if (NULL == handle)
    {
        return error;
    }

    if ((handle->configuration == 0) ||
        (handle->configuration > handle->configStruct->classInfomation->configurations))
    {
        return error;
    }

    interfaceList =
        &handle->configStruct->classInfomation->interfaceList[handle->configuration - 1U];

    /* Find the interface with number == PDBULK_INTERFACE_INDEX */
    for (count = 0U; count < interfaceList->count; count++)
    {
        usb_device_endpoint_init_struct_t epInitStruct;
        usb_device_endpoint_callback_struct_t epCallback;
        if (PDBULK_INTERFACE_INDEX == interfaceList->interfaces[count].interfaceNumber)
        {
            /* Walk the alternate settings to find alternate 0 */
            for (index = 0U;
                 index < interfaceList->interfaces[count].count;
                 index++)
            {
                if (interfaceList->interfaces[count].interface[index].alternateSetting == handle->alternate)
                {
                    interface = &interfaceList->interfaces[count].interface[index];
                    break;
                }
            }
            handle->interfaceNumber = interfaceList->interfaces[count].interfaceNumber;
            break;
        }
    }

    if (NULL == interface)
    {
        return error;
    }

    handle->interfaceHandle = interface;

    for (count = 0U; count < interface->endpointList.count; count++)
    {
        usb_device_endpoint_init_struct_t epInitStruct;
        usb_device_endpoint_callback_struct_t epCallback;
        usb_device_pdbulk_pipe_t *pipe = NULL;

        epInitStruct.zlt = 0U;
        epInitStruct.interval = interface->endpointList.endpoint[count].interval;
        epInitStruct.endpointAddress = interface->endpointList.endpoint[count].endpointAddress;
        epInitStruct.maxPacketSize = interface->endpointList.endpoint[count].maxPacketSize;
        epInitStruct.transferType = interface->endpointList.endpoint[count].transferType;

        /* Remember EP number in the matching pipe slot and initialize its state */
        if ((epInitStruct.endpointAddress & USB_ENDPOINT_NUMBER_MASK) == PDBULK_CTRL_IN_EP)
        {
            pipe = &handle->ctrlIn;
            handle->ctrlIn.ep = PDBULK_CTRL_IN_EP;
            handle->ctrlIn.isBusy = 0U;
            handle->ctrlIn.pipeDataBuffer = (uint8_t *)USB_UNINITIALIZED_VAL_32;
            handle->ctrlIn.pipeStall = 0U;
            handle->ctrlIn.pipeDataLen = 0U;
        }
        else if (((epInitStruct.endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) ==
                  USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) &&
                 ((epInitStruct.endpointAddress & USB_ENDPOINT_NUMBER_MASK) == PDBULK_DATA_IN_EP))
        {
            pipe = &handle->dataIn;
            handle->dataIn.ep = PDBULK_DATA_IN_EP;
            handle->dataIn.isBusy = 0U;
            handle->dataIn.pipeDataBuffer = (uint8_t *)USB_UNINITIALIZED_VAL_32;
            handle->dataIn.pipeStall = 0U;
            handle->dataIn.pipeDataLen = 0U;
        }
        else if (((epInitStruct.endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) ==
                  USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_OUT) &&
                 ((epInitStruct.endpointAddress & USB_ENDPOINT_NUMBER_MASK) == PDBULK_DATA_OUT_EP))
        {
            pipe = &handle->dataOut;
            handle->dataOut.ep = PDBULK_DATA_OUT_EP;
            handle->dataOut.isBusy = 0U;
            handle->dataOut.pipeDataBuffer = (uint8_t *)USB_UNINITIALIZED_VAL_32;
            handle->dataOut.pipeStall = 0U;
            handle->dataOut.pipeDataLen = 0U;
        }

        if (NULL != pipe)
        {
            if ((epInitStruct.endpointAddress & USB_ENDPOINT_NUMBER_MASK) == PDBULK_CTRL_IN_EP)
            {
                epCallback.callbackFn = USB_DevicePdBulkCtrlInCallback;
            }
            else if (((epInitStruct.endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) ==
                      USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) &&
                     ((epInitStruct.endpointAddress & USB_ENDPOINT_NUMBER_MASK) == PDBULK_DATA_IN_EP))
            {
                epCallback.callbackFn = USB_DevicePdBulkDataInCallback;
            }
            else if (((epInitStruct.endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) ==
                      USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_OUT) &&
                     ((epInitStruct.endpointAddress & USB_ENDPOINT_NUMBER_MASK) == PDBULK_DATA_OUT_EP))
            {
                epCallback.callbackFn = USB_DevicePdBulkDataOutCallback;
            }
            else
            {
                epCallback.callbackFn = NULL;
            }
            epCallback.callbackParam = handle;
        }
        else
        {
            epCallback.callbackFn = NULL;
            epCallback.callbackParam = NULL;
        }

        error = USB_DeviceInitEndpoint(handle->handle, &epInitStruct, &epCallback);
        if (kStatus_USB_Success != error)
        {
            return error;
        }
    }

    return kStatus_USB_Success;
}

/*---------------------------------------------------------------------------*/
static usb_status_t USB_DevicePdBulkCtrlInCallback(usb_device_handle handle,
                                                    usb_device_endpoint_callback_message_struct_t *message,
                                                    void *callbackParam)
{
    return USB_DevicePdBulkEvent(callbackParam, PDBULK_CTRL_IN_EP | (USB_IN << 7U), message);
}

/*---------------------------------------------------------------------------*/
static usb_status_t USB_DevicePdBulkDataInCallback(usb_device_handle handle,
                                                    usb_device_endpoint_callback_message_struct_t *message,
                                                    void *callbackParam)
{
    return USB_DevicePdBulkEvent(callbackParam, PDBULK_DATA_IN_EP | (USB_IN << 7U), message);
}

/*---------------------------------------------------------------------------*/
static usb_status_t USB_DevicePdBulkDataOutCallback(usb_device_handle handle,
                                                     usb_device_endpoint_callback_message_struct_t *message,
                                                     void *callbackParam)
{
    return USB_DevicePdBulkEvent(callbackParam, PDBULK_DATA_OUT_EP | (USB_OUT << 7U), message);
}

/*---------------------------------------------------------------------------*/
/* Close all three endpoints. */
static usb_status_t USB_DevicePdBulkEndpointsDeinit(usb_device_pdbulk_struct_t *handle)
{
    usb_status_t error = kStatus_USB_Success;
    uint32_t count;

    if ((NULL == handle->interfaceHandle) ||
        (NULL == handle->interfaceHandle->endpointList.endpoint))
    {
        return kStatus_USB_Error;
    }

    for (count = 0U; count < handle->interfaceHandle->endpointList.count; count++)
    {
        usb_status_t err = USB_DeviceDeinitEndpoint(
            handle->handle,
            handle->interfaceHandle->endpointList.endpoint[count].endpointAddress);
        if (kStatus_USB_Success != err)
        {
            error = err;
        }
    }
    return error;
}

/*******************************************************************************
 * USB_DevicePdBulkEvent
 *
 * Entry point called by the USB device stack for class events.
 ******************************************************************************/
usb_status_t USB_DevicePdBulkEvent(void *handle, uint32_t event, void *param)
{
    usb_device_pdbulk_struct_t *pdBulkHandle;
    usb_status_t error = kStatus_USB_Error;
    uint16_t epNum;
    usb_device_endpoint_callback_message_struct_t *message;

    if ((NULL == handle) || (NULL == param))
    {
        return kStatus_USB_InvalidHandle;
    }
    pdBulkHandle = (usb_device_pdbulk_struct_t *)handle;

    switch ((usb_device_class_event_t)event)
    {
    /*---------------------------------------------------------*/
    case kUSB_DeviceClassEventDeviceReset:
        pdBulkHandle->configuration = 0U;
        pdBulkHandle->alternate = 0xFFU;

        pdBulkHandle->ctrlIn.isBusy = 0U;
        pdBulkHandle->ctrlIn.pipeStall = 0U;
        pdBulkHandle->dataIn.isBusy = 0U;
        pdBulkHandle->dataIn.pipeStall = 0U;
        pdBulkHandle->dataOut.isBusy = 0U;
        pdBulkHandle->dataOut.pipeStall = 0U;
        error = kStatus_USB_Success;
        break;

    /*---------------------------------------------------------*/
    case kUSB_DeviceClassEventSetConfiguration:
    {
        uint8_t *config = (uint8_t *)param;
        if (NULL == pdBulkHandle->configStruct)
        {
            break;
        }
        if (pdBulkHandle->configuration == *config)
        {
            error = kStatus_USB_Success;
            break;
        }
        /* De-init current endpoints (if any) then init the new ones */
        if (0U != pdBulkHandle->configuration)
        {
            (void)USB_DevicePdBulkEndpointsDeinit(pdBulkHandle);
        }
        pdBulkHandle->configuration = *config;
        pdBulkHandle->alternate = 0U;
        error = USB_DevicePdBulkEndpointsInit(pdBulkHandle);
        if (kStatus_USB_Success != error)
        {
#ifdef DEBUG
            usb_echo("PdBulk: endpoint init failed on SetConfiguration!\r\n");
#endif
        }
    }
    break;

    /*---------------------------------------------------------*/
    case kUSB_DeviceClassEventSetInterface:
    {
        /* We only support alternate 0 */
        usb_device_interface_struct_t *iface =
            (usb_device_interface_struct_t *)param;
        if ((NULL == iface) ||
            (0U != iface->alternateSetting))
        {
            error = kStatus_USB_InvalidRequest;
            break;
        }
        error = kStatus_USB_Success;
    }
    break;

    /*---------------------------------------------------------*/
    case kUSB_DeviceClassEventSetEndpointHalt:
    {
        uint8_t *epAddress = (uint8_t *)param;
        if (NULL == epAddress)
        {
            break;
        }
        uint8_t num = (*epAddress) & USB_ENDPOINT_NUMBER_MASK;
        uint8_t dir = (*epAddress) & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK;

        if (num == PDBULK_CTRL_IN_EP)
        {
            pdBulkHandle->ctrlIn.pipeStall = 1U;
        }
        else if ((num == PDBULK_DATA_IN_EP) &&
                 (dir == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN))
        {
            pdBulkHandle->dataIn.pipeStall = 1U;
        }
        else if ((num == PDBULK_DATA_OUT_EP) &&
                 (dir == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_OUT))
        {
            pdBulkHandle->dataOut.pipeStall = 1U;
        }
        error = kStatus_USB_Success;
    }
    break;

    /*---------------------------------------------------------*/
    case kUSB_DeviceClassEventClearEndpointHalt:
    {
        uint8_t *epAddress = (uint8_t *)param;
        if (NULL == epAddress)
        {
            break;
        }
        uint8_t num = (*epAddress) & USB_ENDPOINT_NUMBER_MASK;
        uint8_t dir = (*epAddress) & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK;

        if (num == PDBULK_CTRL_IN_EP)
        {
            pdBulkHandle->ctrlIn.pipeStall = 0U;
            pdBulkHandle->ctrlIn.pipeDataBuffer = NULL;
            pdBulkHandle->ctrlIn.pipeDataLen = 0U;
        }
        else if ((num == PDBULK_DATA_IN_EP) &&
                 (dir == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN))
        {
            pdBulkHandle->dataIn.pipeStall = 0U;
            pdBulkHandle->dataIn.pipeDataBuffer = NULL;
            pdBulkHandle->dataIn.pipeDataLen = 0U;
        }
        else if ((num == PDBULK_DATA_OUT_EP) &&
                 (dir == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_OUT))
        {
            pdBulkHandle->dataOut.pipeStall = 0U;
            pdBulkHandle->dataOut.pipeDataBuffer = NULL;
            pdBulkHandle->dataOut.pipeDataLen = 0U;
        }
        error = kStatus_USB_Success;
    }
    break;

    /*---------------------------------------------------------*/
    /* Endpoint transfer-done callbacks from the USB controller */
    default:
        /* The "event" here is actually the bEndpointAddress when called
         * from the endpoint callback path registered in EndpointsInit.  */
        message = (usb_device_endpoint_callback_message_struct_t *)param;
        if (NULL == message)
        {
            break;
        }
        epNum = (uint8_t)event; /* endpoint address passed as event */

        if ((epNum & USB_ENDPOINT_NUMBER_MASK) == PDBULK_CTRL_IN_EP)
        {
            /* Interrupt IN done */
            pdBulkHandle->ctrlIn.isBusy = 0U;
            if (NULL != pdBulkHandle->configStruct->classCallback)
            {
                (void)pdBulkHandle->configStruct->classCallback(
                    (class_handle_t)pdBulkHandle,
                    kUSB_DevicePdBulkEventCtrlSendDone,
                    message);
            }
        }
        else if (((epNum & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) ==
                  USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) &&
                 ((epNum & USB_ENDPOINT_NUMBER_MASK) == PDBULK_DATA_IN_EP))
        {
            /* Bulk IN done */
            pdBulkHandle->dataIn.isBusy = 0U;
            if (NULL != pdBulkHandle->configStruct->classCallback)
            {
                (void)pdBulkHandle->configStruct->classCallback(
                    (class_handle_t)pdBulkHandle,
                    kUSB_DevicePdBulkEventDataSendDone,
                    message);
            }
        }
        else if (((epNum & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) ==
                  USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_OUT) &&
                 ((epNum & USB_ENDPOINT_NUMBER_MASK) == PDBULK_DATA_OUT_EP))
        {
            /* Bulk OUT done */
            pdBulkHandle->dataOut.isBusy = 0U;
            if (NULL != pdBulkHandle->configStruct->classCallback)
            {
                (void)pdBulkHandle->configStruct->classCallback(
                    (class_handle_t)pdBulkHandle,
                    kUSB_DevicePdBulkEventDataRecvDone,
                    message);
            }
        }
        error = kStatus_USB_Success;
        break;
    }

    return error;
}

/*******************************************************************************
 * USB_DevicePdBulkInit
 ******************************************************************************/
usb_status_t USB_DevicePdBulkInit(uint8_t controllerId,
                                  usb_device_class_config_struct_t *config,
                                  class_handle_t *handle)
{
    usb_device_pdbulk_struct_t *pdBulkHandle;
    usb_status_t error;

    error = USB_DevicePdBulkAllocateHandle(&pdBulkHandle);
    if (kStatus_USB_Success != error)
    {
        return error;
    }

    error = USB_DeviceClassGetDeviceHandle(controllerId, &pdBulkHandle->handle);
    if (kStatus_USB_Success != error)
    {
        return error;
    }

    if (NULL == pdBulkHandle->handle)
    {
        return kStatus_USB_InvalidHandle;
    }

    pdBulkHandle->configStruct = config;
    pdBulkHandle->configuration = 0U;
    pdBulkHandle->alternate = 0xFFU;

    /* Create mutexes */
    pdBulkHandle->ctrlIn.mutex =
        (osa_mutex_handle_t)&pdBulkHandle->ctrlIn.mutexBuffer[0];
    if (KOSA_StatusSuccess != OSA_MutexCreate(pdBulkHandle->ctrlIn.mutex))
    {
#ifdef DEBUG
        usb_echo("PdBulk: ctrlIn mutex create error!\r\n");
#endif
    }

    pdBulkHandle->dataIn.mutex =
        (osa_mutex_handle_t)&pdBulkHandle->dataIn.mutexBuffer[0];
    if (KOSA_StatusSuccess != OSA_MutexCreate(pdBulkHandle->dataIn.mutex))
    {
#ifdef DEBUG
        usb_echo("PdBulk: dataIn mutex create error!\r\n");
#endif
    }

    pdBulkHandle->dataOut.mutex =
        (osa_mutex_handle_t)&pdBulkHandle->dataOut.mutexBuffer[0];
    if (KOSA_StatusSuccess != OSA_MutexCreate(pdBulkHandle->dataOut.mutex))
    {
#ifdef DEBUG
        usb_echo("PdBulk: dataOut mutex create error!\r\n");
#endif
    }

    *handle = (class_handle_t)pdBulkHandle;
    return kStatus_USB_Success;
}

/*******************************************************************************
 * USB_DevicePdBulkDeinit
 ******************************************************************************/
usb_status_t USB_DevicePdBulkDeinit(class_handle_t handle)
{
    usb_device_pdbulk_struct_t *pdBulkHandle = (usb_device_pdbulk_struct_t *)handle;
    usb_status_t error;

    if (NULL == pdBulkHandle)
    {
        return kStatus_USB_InvalidHandle;
    }

    (void)OSA_MutexDestroy(pdBulkHandle->ctrlIn.mutex);
    (void)OSA_MutexDestroy(pdBulkHandle->dataIn.mutex);
    (void)OSA_MutexDestroy(pdBulkHandle->dataOut.mutex);

    error = USB_DevicePdBulkEndpointsDeinit(pdBulkHandle);
    (void)USB_DevicePdBulkFreeHandle(pdBulkHandle);
    return error;
}

/*******************************************************************************
 * USB_DevicePdBulkSendCtrl  – Interrupt IN (control / notification)
 ******************************************************************************/
usb_status_t USB_DevicePdBulkSendCtrl(class_handle_t handle,
                                      uint8_t ep,
                                      uint8_t *buffer,
                                      uint32_t length)
{
    usb_device_pdbulk_struct_t *pdBulkHandle;
    usb_status_t status = kStatus_USB_Error;

    if (NULL == handle)
    {
        return kStatus_USB_InvalidHandle;
    }
    pdBulkHandle = (usb_device_pdbulk_struct_t *)handle;

    if (1U == pdBulkHandle->ctrlIn.isBusy)
    {
        return kStatus_USB_Busy;
    }
    pdBulkHandle->ctrlIn.isBusy = 1U;

    if (0U != pdBulkHandle->ctrlIn.pipeStall)
    {
        pdBulkHandle->ctrlIn.pipeDataBuffer = buffer;
        pdBulkHandle->ctrlIn.pipeDataLen = length;
        return kStatus_USB_Success;
    }

    status = USB_DeviceSendRequest(pdBulkHandle->handle, ep, buffer, length);
    if (kStatus_USB_Success != status)
    {
        pdBulkHandle->ctrlIn.isBusy = 0U;
    }
    return status;
}

/*******************************************************************************
 * USB_DevicePdBulkSendData  – Bulk IN (data device → host)
 ******************************************************************************/
usb_status_t USB_DevicePdBulkSendData(class_handle_t handle,
                                      uint8_t ep,
                                      uint8_t *buffer,
                                      uint32_t length)
{
    usb_device_pdbulk_struct_t *pdBulkHandle;
    usb_status_t status = kStatus_USB_Error;

    if (NULL == handle)
    {
        return kStatus_USB_InvalidHandle;
    }
    pdBulkHandle = (usb_device_pdbulk_struct_t *)handle;

    if (1U == pdBulkHandle->dataIn.isBusy)
    {
        return kStatus_USB_Busy;
    }
    pdBulkHandle->dataIn.isBusy = 1U;

    if (0U != pdBulkHandle->dataIn.pipeStall)
    {
        pdBulkHandle->dataIn.pipeDataBuffer = buffer;
        pdBulkHandle->dataIn.pipeDataLen = length;
        return kStatus_USB_Success;
    }

    status = USB_DeviceSendRequest(pdBulkHandle->handle, ep, buffer, length);
    if (kStatus_USB_Success != status)
    {
        pdBulkHandle->dataIn.isBusy = 0U;
    }
    return status;
}

/*******************************************************************************
 * USB_DevicePdBulkRecvData  – Bulk OUT (data host → device)
 ******************************************************************************/
usb_status_t USB_DevicePdBulkRecvData(class_handle_t handle,
                                      uint8_t ep,
                                      uint8_t *buffer,
                                      uint32_t length)
{
    usb_device_pdbulk_struct_t *pdBulkHandle;
    usb_status_t status = kStatus_USB_Error;

    if (NULL == handle)
    {
        return kStatus_USB_InvalidHandle;
    }
    pdBulkHandle = (usb_device_pdbulk_struct_t *)handle;

    if (1U == pdBulkHandle->dataOut.isBusy)
    {
        return kStatus_USB_Busy;
    }
    pdBulkHandle->dataOut.isBusy = 1U;

    if (0U != pdBulkHandle->dataOut.pipeStall)
    {
        pdBulkHandle->dataOut.pipeDataBuffer = buffer;
        pdBulkHandle->dataOut.pipeDataLen = length;
        return kStatus_USB_Success;
    }

    status = USB_DeviceRecvRequest(pdBulkHandle->handle, ep, buffer, length);
    if (kStatus_USB_Success != status)
    {
        pdBulkHandle->dataOut.isBusy = 0U;
    }
    return status;
}
