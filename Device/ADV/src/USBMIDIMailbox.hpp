#pragma once
#include <array>
#include <atomic>
#include <cstdint>
namespace adv {
// One USB task producer, one UI consumer. DSP events are still produced only
// by the UI. Receiver must never wait for the display or audio callback.
struct USBMIDIMailbox {
    static constexpr unsigned capacity=256;
    std::array<uint32_t,capacity> messages{};
    std::atomic<uint32_t> written{0},read{0},overflows{0},noteOns{0},noteOffs{0};
    std::atomic<bool> panic{false};
    void push(unsigned status,unsigned a,unsigned b){
        unsigned type=status&0xf0;
        if(type==0x90&&b)noteOns.fetch_add(1,std::memory_order_relaxed);
        else if(type==0x80||(type==0x90&&!b))noteOffs.fetch_add(1,std::memory_order_relaxed);
        auto w=written.load(std::memory_order_relaxed);
        if(w-read.load(std::memory_order_acquire)>=capacity){overflows.fetch_add(1);panic.store(true,std::memory_order_release);return;}
        messages[w%capacity]=status|(a<<8)|(b<<16);written.store(w+1,std::memory_order_release);
    }
    bool pop(uint32_t& message){
        auto r=read.load(std::memory_order_relaxed);
        if(r==written.load(std::memory_order_acquire))return false;
        message=messages[r%capacity];read.store(r+1,std::memory_order_release);return true;
    }
    bool consumePanic(){
        if(!panic.exchange(false,std::memory_order_acq_rel))return false;
        read.store(written.load(std::memory_order_acquire),std::memory_order_release);return true;
    }
};
}
