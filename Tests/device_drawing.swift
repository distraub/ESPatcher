import Foundation
@main struct DrawingTest {
 static func main() throws {
  let data=try Data(contentsOf:URL(fileURLWithPath:"/private/tmp/ep-vector-home.draw"))
  let commands=DeviceDrawingCommand.decode(data,width:320,height:240)!
  precondition(commands.contains{$0.operation==4 && $0.text.contains("HOME")})
  precondition(DeviceDrawingCommand.decode(data,width:240,height:135)==nil)
  precondition(DeviceDrawingCommand.decode(data.dropLast(),width:320,height:240)==nil)
  var bad=data;bad.replaceSubrange(24..<28,with:withUnsafeBytes(of:Float.nan.bitPattern.littleEndian,Array.init))
  precondition(DeviceDrawingCommand.decode(bad,width:320,height:240)==nil)
  print("PASS: Swift EDV1 decoder accepts actual WASM frame and rejects invalid dimensions, truncation and nonfinite geometry")
 }
}
