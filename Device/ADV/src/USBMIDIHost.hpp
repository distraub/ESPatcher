#pragma once
#include "USBMIDIPackets.hpp"
#include "USBPendingDevices.hpp"
#include "USBTrace.hpp"
#if defined(GS_REQUIRE_USB_HUBS) && !CONFIG_USB_HOST_HUBS_SUPPORTED
#error The hub target requires an SDK built with CONFIG_USB_HOST_HUBS_SUPPORTED
#endif
#include <usb/usb_host.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <atomic>
#if defined(GS_REQUIRE_USB_HUBS)
#include <hal/usb_dwc_ll.h>
#include <soc/rtc_cntl_reg.h>
#endif
namespace adv {
// All host/client API calls and callbacks run in the dedicated USB task.
// The caller supplies a bounded mailbox; callbacks never touch the DSP queue.
class USBMIDIHost {
    portMUX_TYPE statusMux=portMUX_INITIALIZER_UNLOCKED;
    char status[40]="Mac MIDI bridge";
    usb_host_client_handle_t client=nullptr;
    usb_device_handle_t device=nullptr;
    usb_transfer_t* transfer=nullptr;
    int interface=-1;USBPendingDevices pendingDevices;
    bool gone=false,inFlight=false,complete=false;
    TickType_t lastProbe=0;
#if defined(GS_REQUIRE_USB_HUBS)
    unsigned lastControllerMode=2; // Neither valid hardware mode: log the first sample.
#endif
    void (*receive)(unsigned,unsigned,unsigned)=nullptr;
    void (*panic)()=nullptr;
#if CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK
    static bool enumerate(const usb_device_desc_t* descriptor,uint8_t* configuration){
        *configuration=1;
        bool allow=enumerateUSBDevice(descriptor->idVendor,descriptor->idProduct,descriptor->bDeviceClass);
        usbtrace::log("enumeration %s %04x:%04x class=%02x\n",allow?"allow":"skip",
            descriptor->idVendor,descriptor->idProduct,descriptor->bDeviceClass);
        return allow;
    }
#endif
    static void event(const usb_host_client_event_msg_t* event,void* context){
        auto& self=*static_cast<USBMIDIHost*>(context);
        if(event->event==USB_HOST_CLIENT_EVENT_NEW_DEV){usbtrace::log("NEW_DEV address=%u\n",event->new_dev.address);self.seenDevices.fetch_add(1);self.pendingDevices.add(event->new_dev.address);}
        else if(event->event==USB_HOST_CLIENT_EVENT_DEV_GONE&&event->dev_gone.dev_hdl==self.device){
            usbtrace::log("DEV_GONE active device\n");self.gone=true;if(self.panic)self.panic();
        }
    }
    static void received(usb_transfer_t* transfer){
        auto& self=*static_cast<USBMIDIHost*>(transfer->context);
        self.inFlight=false;self.complete=true;
    }
    void close(){
        if(transfer){usb_host_transfer_free(transfer);transfer=nullptr;}
        if(device){if(interface>=0)usb_host_interface_release(client,device,interface);usb_host_device_close(client,device);device=nullptr;}
        interface=-1;gone=complete=false;
    }
    void connect(unsigned address){
        usbtrace::log("open address=%u heap=%u\n",address,ESP.getFreeHeap());openAttempts.fetch_add(1);
        auto result=usb_host_device_open(client,address,&device);
        if(result!=ESP_OK){usbtrace::log("open failed %s (0x%x)\n",esp_err_to_name(result),result);lastError.store(result);setStatus("USB open failed");return;}
        const usb_device_desc_t* descriptor=nullptr;
        if(usb_host_get_device_descriptor(device,&descriptor)==ESP_OK&&descriptor){lastDevice.store((unsigned(descriptor->idVendor)<<16)|descriptor->idProduct);lastClass.store(descriptor->bDeviceClass);usbtrace::log("device %04x:%04x class=%02x ep0=%u configs=%u\n",descriptor->idVendor,descriptor->idProduct,descriptor->bDeviceClass,descriptor->bMaxPacketSize0,descriptor->bNumConfigurations);}
        const usb_config_desc_t* config=nullptr;
        result=usb_host_get_active_config_descriptor(device,&config);
        if(result!=ESP_OK||!config||config->wTotalLength>4096){lastError.store(result==ESP_OK?ESP_ERR_INVALID_SIZE:result);close();setStatus("USB config failed");return;}
        usb_device_info_t info{};if(usb_host_device_info(device,&info)==ESP_OK)usbtrace::log("speed=%u address=%u config=%u\n",unsigned(info.speed),info.dev_addr,info.bConfigurationValue);
        usbtrace::log("config total=%u interfaces=%u attributes=%02x power2mA=%u\n",config->wTotalLength,config->bNumInterfaces,config->bmAttributes,config->bMaxPower);
        const auto* bytes=reinterpret_cast<const uint8_t*>(config);
        for(size_t offset=0;offset+2<=config->wTotalLength;){
            const auto* d=bytes+offset;unsigned n=d[0];if(n<2||offset+n>config->wTotalLength)break;
            if(d[1]==4&&n>=9)usbtrace::log("interface=%u alt=%u eps=%u class=%02x/%02x/%02x\n",d[2],d[3],d[4],d[5],d[6],d[7]);
            if(d[1]==5&&n>=7)usbtrace::log(" endpoint=%02x type=%u packet=%u interval=%u\n",d[2],d[3]&3,d[4]|(unsigned(d[5])<<8),d[6]);
            offset+=n;
        }
        auto endpoint=findUSBMIDIEndpoint(reinterpret_cast<const uint8_t*>(config),config->wTotalLength);
        if(endpoint.interface<0){lastError.store(ESP_ERR_NOT_SUPPORTED);close();setStatus("Not USB MIDI 1.0");return;}
        usbtrace::log("claim interface=%d alt=0 IN=%02x packet=%u\n",endpoint.interface,endpoint.endpoint,endpoint.packetSize);
        result=usb_host_interface_claim(client,device,endpoint.interface,0);
        usbtrace::log("claim result=%s (0x%x) heap=%u\n",esp_err_to_name(result),result,ESP.getFreeHeap());
        if(result!=ESP_OK){lastError.store(result);close();setStatus("USB claim failed");return;}
        interface=endpoint.interface;
        result=usb_host_transfer_alloc(endpoint.packetSize,0,&transfer);
        if(result!=ESP_OK){lastError.store(result);close();setStatus("USB buffer failed");return;}
        transfer->device_handle=device;transfer->bEndpointAddress=endpoint.endpoint;transfer->num_bytes=endpoint.packetSize;
        transfer->callback=received;transfer->context=this;
        lastError.store(0);
        if(descriptor)setStatus("USB MIDI %04X:%04X",descriptor->idVendor,descriptor->idProduct);
        else setStatus("USB MIDI connected");
    }
public:
    std::atomic<unsigned> badPackets{0},rootState{0},libraryDevices{0},seenDevices{0},openAttempts{0},lastDevice{0},lastClass{0},lastError{0};
    bool active=false;
    void setStatus(const char* format,...){
        char text[40]{};va_list args;va_start(args,format);vsnprintf(text,sizeof(text),format,args);va_end(args);
        usbtrace::log("status: %s\n",text);
        portENTER_CRITICAL(&statusMux);memcpy(status,text,sizeof(status));portEXIT_CRITICAL(&statusMux);
    }
    void copyStatus(char (&text)[40]){
        portENTER_CRITICAL(&statusMux);memcpy(text,status,sizeof(status));portEXIT_CRITICAL(&statusMux);
        text[39]=0;
    }
    bool begin(void (*receiver)(unsigned,unsigned,unsigned),void (*silence)()){
        receive=receiver;panic=silence;
        usb_host_config_t config{};config.intr_flags=ESP_INTR_FLAG_LEVEL1;
        // Let IDF own the internal PHY, force OTG host mode and configure D+/D-
        // pull-downs. This cannot alter the board's fixed USB-C CC resistors.
        config.skip_phy_setup=false;
#if CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK
        config.enum_filter_cb=enumerate;
#endif
        usbtrace::log("install host: SDK=%s internal PHY, SDK role setup, hubs=%u\n",
            ESP.getSdkVersion(),unsigned(CONFIG_USB_HOST_HUBS_SUPPORTED));
        auto result=usb_host_install(&config);
        if(result!=ESP_OK){usbtrace::log("install failed %s (0x%x)\n",esp_err_to_name(result),result);lastError.store(result);setStatus("USB install error %d",int(result));return false;}
        usb_host_client_config_t cfg{};cfg.max_num_event_msg=16;cfg.async.client_event_callback=event;cfg.async.callback_arg=this;
        result=usb_host_client_register(&cfg,&client);
        if(result!=ESP_OK){usb_host_uninstall();setStatus("USB client error %d",int(result));return false;}
        active=true;
#if CONFIG_USB_HOST_HUBS_SUPPORTED
        setStatus("USB MIDI: hub or controller");
#else
        setStatus("USB MIDI: plug controller");
#endif
        return true;
    }
    void poll(){
        if(!active)return;
        uint32_t flags=0;usb_host_lib_handle_events(0,&flags);usb_host_client_handle_events(client,0);
        if(xTaskGetTickCount()-lastProbe>=pdMS_TO_TICKS(250)){
            lastProbe=xTaskGetTickCount();
#if defined(GS_REQUIRE_USB_HUBS)
            // Observe only: never acknowledge or change controller status bits.
            // CURMOD verifies actual DWC data role, independently of root attach.
            auto* hw=USB_DWC_LL_GET_HW(0);
            unsigned mode=hw->gintsts_reg.curmod;
            if(lastControllerMode!=mode){
                lastControllerMode=mode;
                usbtrace::log("controller role=%s GUSBCFG=%08x GOTGCTL=%08x RTC_USB=%08x\n",
                    mode?"HOST":"DEVICE",hw->gusbcfg_reg.val,hw->gotgctl_reg.val,
                    unsigned(REG_READ(RTC_CNTL_USB_CONF_REG)));
            }
            auto root=USB_DWC_LL_GET_HW(0)->hprt_reg.val;
            // HPRT line-status bits 10/11 follow ordinary bus traffic. Keep the
            // raw value for UI, but do not let those bits flood the trace ring.
            if(((rootState.exchange(root)^root)&~(3u<<10))!=0)usbtrace::log("root HPRT=%08x link=%u enable=%u power=%u\n",root,root&1,(root>>2)&1,(root>>12)&1);
#endif
            usb_host_lib_info_t info{};if(usb_host_lib_info(&info)==ESP_OK&&libraryDevices.exchange(info.num_devices)!=info.num_devices)usbtrace::log("library devices=%u clients=%u\n",info.num_devices,info.num_clients);
        }
        if(gone){
            if(inFlight){usb_host_endpoint_halt(device,transfer->bEndpointAddress);usb_host_endpoint_flush(device,transfer->bEndpointAddress);return;}
            close();setStatus("USB MIDI disconnected");
        }
        if(!device){unsigned address=pendingDevices.take();if(address)connect(address);}
        if(complete){
            complete=false;
            if(transfer->status==USB_TRANSFER_STATUS_COMPLETED){if(receive)badPackets.fetch_add(decodeUSBMIDI(transfer->data_buffer,transfer->actual_num_bytes,receive),std::memory_order_relaxed);}
            else{usbtrace::log("transfer status=%u actual=%u\n",unsigned(transfer->status),unsigned(transfer->actual_num_bytes));if(panic)panic();setStatus("USB read error: reconnect");gone=true;return;}
        }
        if(transfer&&!inFlight){
            auto result=usb_host_transfer_submit(transfer);
            if(result==ESP_OK)inFlight=true;
            else{usbtrace::log("submit failed %s (0x%x)\n",esp_err_to_name(result),result);if(panic)panic();setStatus("USB submit error");gone=true;}
        }
    }
};
}
