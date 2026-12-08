#import "DeviceAudioUnit.h"
#include "../../Core/DeviceHost.hpp"
@interface EPDeviceAudioUnit ()
@property(nonatomic,readwrite) AUParameterTree *parameterTree;
@end
@implementation EPDeviceAudioUnit {
 std::unique_ptr<ep::DeviceHost> _host;
 AUAudioUnitBus *_bus;AUAudioUnitBusArray *_outputs;
}
@synthesize parameterTree=_parameterTree;
- (instancetype)initWithComponentDescription:(AudioComponentDescription)d options:(AudioComponentInstantiationOptions)o error:(NSError**)error {
 self=[super initWithComponentDescription:d options:o error:error];if(!self)return nil;_host=std::make_unique<ep::DeviceHost>();
 _bus=[[AUAudioUnitBus alloc]initWithFormat:[[AVAudioFormat alloc]initStandardFormatWithSampleRate:48000 channels:2] error:error];if(!_bus)return nil;
 _outputs=[[AUAudioUnitBusArray alloc]initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses:@[_bus]];
 NSMutableArray *params=[NSMutableArray array];for(unsigned i=0;i<8;i++)[params addObject:[AUParameterTree createParameterWithIdentifier:[NSString stringWithFormat:@"control%u",i+1] name:[NSString stringWithFormat:@"Control %u",i+1] address:i min:0 max:1 unit:kAudioUnitParameterUnit_Generic unitName:nil flags:kAudioUnitParameterFlag_IsReadable|kAudioUnitParameterFlag_IsWritable valueStrings:nil dependentParameters:nil]];
 _parameterTree=[AUParameterTree createTreeWithChildren:params];auto*h=_host.get();
 _parameterTree.implementorValueObserver=^(AUParameter*p,AUValue v){if(p.address<8&&std::isfinite(v))h->enqueue({EP_CONTROL,uint32_t(p.address),uint32_t(std::clamp(v,0.f,1.f)*65535),0});};
 _parameterTree.implementorValueProvider=^AUValue(AUParameter*p){return p.address<8?h->positions[p.address].load():0;};
 self.maximumFramesToRender=4096;
 // Discover bundled modules. No identity, parameter or page knowledge in the host.
 NSArray<NSURL*>*urls=[[[NSBundle bundleForClass:self.class] URLsForResourcesWithExtension:@"epwasm" subdirectory:@"Modules"] sortedArrayUsingComparator:^NSComparisonResult(NSURL*a,NSURL*b){return [a.lastPathComponent compare:b.lastPathComponent];}];
 if(urls.count){NSData*data=[NSData dataWithContentsOfURL:urls[0] options:0 error:error];if(!data||![self loadDeviceData:data state:nil error:error])return nil;_host->begin();}
 return self;
}
- (AUAudioUnitBusArray*)outputBusses{return _outputs;}
- (NSArray<NSNumber*>*)channelCapabilities{return @[@0,@2];}
- (BOOL)canProcessInPlace{return NO;}
- (BOOL)allocateRenderResourcesAndReturnError:(NSError**)error {
 auto f=_bus.format;if(f.channelCount!=2||f.commonFormat!=AVAudioPCMFormatFloat32||f.isInterleaved||f.sampleRate<8000||f.sampleRate>192000){if(error)*error=[NSError errorWithDomain:NSOSStatusErrorDomain code:kAudioUnitErr_FormatNotSupported userInfo:nil];return NO;}
 if(![super allocateRenderResourcesAndReturnError:error])return NO;
 try{_host->prepare(unsigned(f.sampleRate));return YES;}catch(std::exception&e){if(error)*error=[NSError errorWithDomain:@"ESPatcherDevice" code:1 userInfo:@{NSLocalizedDescriptionKey:@(e.what())}];[super deallocateRenderResources];return NO;}
}
- (BOOL)loadDeviceData:(NSData*)data state:(NSData*)state error:(NSError**)error {
 try{if(data.length>4*1024*1024||state.length>EP_STATE_MAX)throw std::runtime_error("Device module or state exceeds limits");std::vector<uint8_t>bytes(data.length);memcpy(bytes.data(),data.bytes,data.length);_host->load(std::move(bytes),(const uint8_t*)state.bytes,unsigned(state.length));return YES;}
 catch(std::exception&e){if(error)*error=[NSError errorWithDomain:@"ESPatcherDevice" code:1 userInfo:@{NSLocalizedDescriptionKey:@(e.what())}];return NO;}
}
- (void)sendDeviceEvent:(uint32_t)t a:(uint32_t)a b:(uint32_t)b c:(uint32_t)c{_host->enqueue({t,a,b,c});}
- (void)panic{_host->enqueue({EP_PANIC,0,0,0});}
- (void)reset{[super reset];[self panic];}
- (AUScheduleMIDIEventBlock)scheduleMIDIEventBlock {auto*h=_host.get();return ^(AUEventSampleTime time,uint8_t cable,NSInteger n,const uint8_t*p){if(!p||n<1)return;unsigned status=p[0],kind=status&240;unsigned required=status>=0xf8?1:(kind==0xc0||kind==0xd0?2:3);if(n>=required)h->enqueue({EP_MIDI,status,n>1?p[1]:0u,n>2?p[2]:0u});};}
- (NSString*)deviceName{return @(_host->descriptor().name.c_str());}
- (NSDictionary*)deviceSnapshot {
 auto s=std::make_unique<ep::Snapshot>();_host->snapshot(*s);NSMutableArray*controls=[NSMutableArray array],*pads=[NSMutableArray array],*hints=[NSMutableArray array];
 auto text=[](const char*s){return [[NSString alloc]initWithBytes:s length:strlen(s) encoding:NSASCIIStringEncoding]?:@"";};
 for(auto&k:s->feedback.controls)[controls addObject:@{@"label":text(k.label),@"value":text(k.value),@"position":@(k.position),@"enabled":@(k.enabled!=0)}];
 for(auto&p:s->feedback.pads)[pads addObject:@{@"label":text(p.label),@"color":@(p.color)}];for(auto&k:s->feedback.hints)[hints addObject:text(k)];
 NSMutableArray*palette=[NSMutableArray array];if(s->hasUI)for(unsigned i=0;i<7;i++)[palette addObject:@(s->ui[i])];
 return @{@"palette":palette,@"selectedControls":@(s->ui[7]),@"drawing":[NSData dataWithBytes:s->drawing.data() length:s->drawingBytes],@"auxiliaryDrawing":[NSData dataWithBytes:s->auxiliaryDrawing.data() length:s->auxiliaryDrawingBytes],@"auxiliaryWidth":@(s->auxiliaryWidth),@"auxiliaryHeight":@(s->auxiliaryHeight),@"auxiliary":[NSData dataWithBytes:s->auxiliary.data() length:s->auxiliaryWidth*s->auxiliaryHeight*2],@"width":@(s->width),@"height":@(s->height),@"pixels":[NSData dataWithBytes:s->pixels.data() length:s->width*s->height*2],@"controls":controls,@"pads":pads,@"hints":hints,@"title":text(s->feedback.title),@"faulted":@(s->faulted)};
}
- (NSDictionary*)fullState {NSMutableDictionary*s=[[super fullState]mutableCopy]?:[NSMutableDictionary dictionary];auto capture=_host->capture();if(!capture.module.empty()){s[@"ep.device.v2"]=[NSData dataWithBytes:capture.module.data() length:capture.module.size()];s[@"ep.state.v2"]=[NSData dataWithBytes:capture.state.data() length:capture.state.size()];}return s;}
- (void)setFullState:(NSDictionary*)state {id module=state[@"ep.device.v2"],saved=state[@"ep.state.v2"];if(![module isKindOfClass:NSData.class]||(saved&&![saved isKindOfClass:NSData.class]))return;if([self loadDeviceData:module state:saved error:nil])[super setFullState:state];}
- (AUInternalRenderBlock)internalRenderBlock {auto*h=_host.get();return ^AUAudioUnitStatus(AudioUnitRenderActionFlags*flags,const AudioTimeStamp*time,AUAudioFrameCount frames,NSInteger bus,AudioBufferList*out,const AURenderEvent*events,AURenderPullInputBlock pull){
 if(bus!=0)return kAudioUnitErr_InvalidElement;if(frames>4096)return kAudioUnitErr_TooManyFramesToProcess;if(!out||out->mNumberBuffers!=2)return kAudioUnitErr_FormatNotSupported;
 for(unsigned c=0;c<2;c++)if(out->mBuffers[c].mData&&out->mBuffers[c].mDataByteSize<frames*4)return kAudio_ParamError;
 h->begin();unsigned offset=0;int64_t start=time?int64_t(time->mSampleTime):0;
 for(auto*e=events;e;e=e->head.next){unsigned pos=e->head.eventSampleTime==AUEventSampleTimeImmediate?offset:unsigned(std::clamp<int64_t>(e->head.eventSampleTime-start,offset,frames));if(pos>offset){h->render(offset,pos-offset);offset=pos;}
 if(e->head.eventType==AURenderEventMIDI){auto&m=e->MIDI;if(m.length>=1){unsigned status=m.data[0],kind=status&240,required=status>=0xf8?1:(kind==0xc0||kind==0xd0?2:3);if(m.length>=required)h->event({EP_MIDI,status,m.length>1?m.data[1]:0u,m.length>2?m.data[2]:0u});}}
 else if(e->head.eventType==AURenderEventParameter||e->head.eventType==AURenderEventParameterRamp){auto&p=e->parameter;if(p.parameterAddress<8&&std::isfinite(p.value))h->event({EP_CONTROL,uint32_t(p.parameterAddress),uint32_t(std::clamp(p.value,0.f,1.f)*65535),0});}}
 if(offset<frames)h->render(offset,frames-offset);for(unsigned c=0;c<2;c++){float*src=c?h->right.data():h->left.data();if(out->mBuffers[c].mData)memcpy(out->mBuffers[c].mData,src,frames*4);else out->mBuffers[c].mData=src;out->mBuffers[c].mDataByteSize=frames*4;out->mBuffers[c].mNumberChannels=1;}if(flags)*flags&=~kAudioUnitRenderAction_OutputIsSilence;return noErr;};}
@end
