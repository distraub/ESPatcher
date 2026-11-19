import Foundation

@main
struct DeviceStateFileTests {
    static func main() throws {
        for entry in try JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: "Firmware/Modules/devices.json"))) as! [[String: String]] {
            let module = try Data(contentsOf: URL(fileURLWithPath: entry["path"]!))
            let saved = try DeviceStateFile(module: module, state: Data([0, 128, 255]))
            let encoded = try saved.encoded()
            let restored = try DeviceStateFile.decode(encoded)
            precondition(restored.module == saved.module && restored.state == saved.state)
        }
        for text in [
            "{\"format\":\"wrong\",\"module\":[0],\"state\":[]}",
            "{\"format\":\"ep-state-2\",\"module\":[],\"state\":[]}",
            "{\"format\":\"ep-state-2\",\"module\":[256],\"state\":[]}",
            "{\"format\":\"ep-state-2\",\"module\":[-1],\"state\":[]}",
            "{\"format\":\"ep-state-2\",\"module\":[1.5],\"state\":[]}",
            "{\"format\":\"ep-state-2\",\"module\":[true],\"state\":[]}"
        ] {
            do { _ = try DeviceStateFile.decode(Data(text.utf8)); preconditionFailure("Accepted corrupt state") }
            catch {}
        }
        do { _ = try DeviceStateFile(module: Data([0]), state: Data(repeating: 0, count: 16_385)); preconditionFailure("Accepted oversized state") }
        catch {}
        // Native encoder output will be loaded into a real browser module by Node.
        let bytes = try Data(contentsOf: URL(fileURLWithPath: "Firmware/Modules/00-amsynth.epwasm"))
        let output = try DeviceStateFile(module: bytes, state: Data()).encoded()
        try output.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
        print("State file: all bundled module bytes round-trip; corrupt bytes, wrong format and oversize state rejected")
    }
}
