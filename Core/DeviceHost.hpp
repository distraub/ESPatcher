#pragma once
#include "DeviceRuntime.hpp"
#include <atomic>
#include <memory>
#include <mutex>
namespace ep {
struct Input {uint32_t type,a,b,c;};
// One render owner, serialized control-side producers. No instrument identifiers,
// parameter meanings, pages, chord logic or display drawing are present here.
class DeviceHost {
 std::unique_ptr<DeviceRuntime> modules[2];std::vector<uint8_t> data[2];
 std::atomic<int> active{-1},pending{-1};std::mutex control,producer,reader;
 struct Queued {Input input;uint64_t generation;};
 std::array<Queued,512> queue{};uint64_t queueGeneration=0;std::atomic<unsigned> read{0},write{0};
 std::atomic<bool> overflow{false},fault{false};unsigned cutoff[2]{};uint64_t generations[2]{},serial=0;
 std::array<Snapshot,3> pictures{};unsigned back=2,front=0;
 std::atomic<unsigned> middle{1};unsigned tickFrames=0;uint64_t samples=0;unsigned rate=48000;
 unsigned fade=0;float lastL=0,lastR=0,fromL=0,fromR=0;
 void publish(){auto&s=pictures[back];if(auto*m=current()){s.generation=generations[active.load(std::memory_order_relaxed)];m->tick(uint32_t(samples*1000/rate),s);fault.store(m->faulted());}for(unsigned i=0;i<8;i++)positions[i].store(s.feedback.controls[i].position,std::memory_order_relaxed);back=middle.exchange(back|4,std::memory_order_acq_rel)&3;}
 DeviceRuntime*current(){int i=active.load(std::memory_order_relaxed);return i>=0?modules[i].get():nullptr;}
public:
 std::array<float,4096> left{},right{};
 std::array<std::atomic<float>,8> positions{};
 DeviceHost(){static_assert(std::atomic<unsigned>::is_always_lock_free);}
 void load(std::vector<uint8_t> bytes,const uint8_t*state=nullptr,unsigned stateSize=0){
  std::lock_guard lock(control);if(pending.load(std::memory_order_acquire)>=0)throw std::runtime_error("A device switch is pending");int slot=active.load(std::memory_order_acquire)==0?1:0;
  auto candidate=std::make_unique<DeviceRuntime>(bytes,rate);if(stateSize)candidate->restore(state,stateSize);
  modules[slot]=std::move(candidate);data[slot]=std::move(bytes);generations[slot]=++serial;
  std::lock_guard inputLock(producer);cutoff[slot]=write.load(std::memory_order_acquire);queueGeneration=generations[slot];pending.store(slot,std::memory_order_release);
 }
 void prepare(unsigned sr){std::lock_guard lock(control);rate=sr;for(auto&m:modules)if(m){auto saved=std::make_unique<Snapshot>();m->tick(0,*saved);m->prepare(rate);if(saved->stateBytes)m->restore(saved->state.data(),saved->stateBytes);}samples=tickFrames=0;}
 void enqueue(Input e){std::lock_guard lock(producer);auto w=write.load(std::memory_order_relaxed);if(w-read.load(std::memory_order_acquire)>=queue.size()){overflow.store(true);return;}queue[w%queue.size()]={e,queueGeneration};write.store(w+1,std::memory_order_release);}
 void event(Input e){if(auto*m=current())m->event(e.type,e.a,e.b,e.c);}
 void begin(){int next=pending.load(std::memory_order_acquire);if(next>=0){active.store(next,std::memory_order_release);auto r=read.load(std::memory_order_relaxed);if(cutoff[next]-r<=queue.size())read.store(cutoff[next],std::memory_order_release);samples=tickFrames=0;fade=128;fromL=lastL;fromR=lastR;fault.store(false);pending.store(-1,std::memory_order_release);publish();}
  auto r=read.load(std::memory_order_relaxed),w=write.load(std::memory_order_acquire);if(overflow.exchange(false)){event({EP_PANIC,0,0,0});r=w;}int index=active.load(std::memory_order_relaxed);uint64_t generation=index>=0?generations[index]:0;while(r!=w){auto&e=queue[r%queue.size()];if(e.generation>generation)break;if(e.generation==generation)event(e.input);r++;}read.store(r,std::memory_order_release);
 }
 void render(unsigned offset,unsigned count){auto*m=current();if(m)m->render(left.data()+offset,right.data()+offset,count);else{std::fill_n(left.data()+offset,count,0);std::fill_n(right.data()+offset,count,0);}if(m)fault.store(m->faulted());
  for(unsigned i=offset;i<offset+count;i++){if(fade){float old=fade/128.f;left[i]=left[i]*(1-old)+fromL*old;right[i]=right[i]*(1-old)+fromR*old;fade--;}lastL=left[i];lastR=right[i];}
  samples+=count;tickFrames+=count;if(tickFrames>=rate/30){tickFrames%=std::max(1u,rate/30);publish();}
 }
 void snapshot(Snapshot&out){std::lock_guard lock(reader);if(middle.load(std::memory_order_acquire)&4)front=middle.exchange(front,std::memory_order_acq_rel)&3;out=pictures[front];out.faulted=fault.load();}
 struct Capture {std::vector<uint8_t> module,state;};
 Capture capture(){std::lock_guard lock(control);auto s=std::make_unique<Snapshot>();snapshot(*s);for(unsigned i=0;i<2;i++)if(s->generation&&generations[i]==s->generation)return {data[i],std::vector<uint8_t>(s->state.begin(),s->state.begin()+s->stateBytes)};int i=active.load(std::memory_order_acquire);return {i>=0?data[i]:std::vector<uint8_t>{},{}};}
 std::vector<uint8_t> moduleBytes(){std::lock_guard lock(control);int i=active.load(std::memory_order_acquire);return i>=0?data[i]:std::vector<uint8_t>{};}
 Descriptor descriptor(){std::lock_guard lock(control);int i=pending.load(std::memory_order_acquire);if(i<0)i=active.load(std::memory_order_acquire);return i>=0?modules[i]->descriptor:Descriptor{};}
};
}
