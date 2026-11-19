#import "../Apple/Shared/DeviceAudioUnit.h"
#include <cassert>
#include <iostream>
#include <cmath>
int main(){@autoreleasepool{
 AudioComponentDescription d={kAudioUnitType_MusicDevice,'gsm5','MSND',0,0};NSError*error=nil;
 EPDeviceAudioUnit*u=[[EPDeviceAudioUnit alloc]initWithComponentDescription:d options:0 error:&error];assert(u&&!error);assert(u.parameterTree.allParameters.count==8);for(AUParameter*p in u.parameterTree.allParameters)assert([p.identifier hasPrefix:@"control"]);
 assert([u allocateRenderResourcesAndReturnError:&error]);struct Stereo{UInt32 count;AudioBuffer b[2];}out={2,{{1,512*4,nullptr},{1,512*4,nullptr}}};AudioTimeStamp t={};t.mFlags=kAudioTimeStampSampleTimeValid;AudioUnitRenderActionFlags flags=0;
 auto render=[&]{out.b[0].mData=out.b[1].mData=nullptr;assert(u.internalRenderBlock(&flags,&t,512,0,(AudioBufferList*)&out,nullptr,nil)==0);t.mSampleTime+=512;};
 NSArray*inventory=[NSJSONSerialization JSONObjectWithData:[NSData dataWithContentsOfFile:@"Firmware/Modules/devices.json"] options:0 error:&error];assert(inventory.count);
 for(NSDictionary*entry in inventory){NSString*name=entry[@"name"];NSData*bytes=[NSData dataWithContentsOfFile:entry[@"path"]];assert(bytes&&[u loadDeviceData:bytes state:nil error:&error]);render();[u sendDeviceEvent:3 a:0 b:100 c:0];double energy=0;for(int n=0;n<16;n++){render();for(unsigned i=0;i<512;i++){float x=((float*)out.b[0].mData)[i];assert(std::isfinite(x));energy+=x*x;}}assert(energy>.001);[u panic];render();auto saved=u.fullState;assert([saved[@"ep.device.v2"]isEqual:bytes]);assert([saved[@"ep.state.v2"]length]>0);u.fullState=saved;render();assert(![u.deviceSnapshot[@"faulted"]boolValue]);std::cout<<name.UTF8String<<": headless AU audio, opaque fullState restore passed\n";}
 [u deallocateRenderResources];
}}
