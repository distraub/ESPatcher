#import <AVFoundation/AVFoundation.h>
NS_ASSUME_NONNULL_BEGIN
@interface EPDeviceAudioUnit : AUAudioUnit
- (void)sendDeviceEvent:(uint32_t)type a:(uint32_t)a b:(uint32_t)b c:(uint32_t)c;
- (void)panic;
- (BOOL)loadDeviceData:(NSData*)data state:(nullable NSData*)state error:(NSError**)error NS_SWIFT_NAME(loadDevice(_:state:));
- (NSDictionary*)deviceSnapshot;
@property(nonatomic,readonly) NSString*deviceName;
@end
NS_ASSUME_NONNULL_END
