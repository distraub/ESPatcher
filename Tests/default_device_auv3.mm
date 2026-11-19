#import "../Apple/Shared/DeviceAudioUnit.h"
#include <cassert>
#include <iostream>
int main(){@autoreleasepool{
 AudioComponentDescription d={kAudioUnitType_MusicDevice,'gsm5','MSND',0,0};NSError*error=nil;
 EPDeviceAudioUnit*u=[[EPDeviceAudioUnit alloc]initWithComponentDescription:d options:0 error:&error];assert(u&&!error);assert([u.deviceName isEqual:@"AMSynth"]);assert(u.parameterTree.allParameters.count==8);auto snapshot=u.deviceSnapshot;assert([snapshot[@"title"]isEqual:@"AMSYNTH ANALOG"]);assert([snapshot[@"controls"][0][@"label"]isEqual:@"CUTOFF"]);assert([snapshot[@"controls"][5][@"value"]isEqual:@"80 %"]);assert([u allocateRenderResourcesAndReturnError:&error]);assert(![u.deviceSnapshot[@"faulted"]boolValue]);[u deallocateRenderResources];std::cout<<"Bundled AU: default guest starts before any editor, with guest-provided controls\n";
}}
