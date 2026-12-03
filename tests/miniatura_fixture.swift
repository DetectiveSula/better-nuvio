// Makes the video fixtures for tests/miniatura_motor.sh with AVFoundation (no
// ffmpeg CLI needed): 60 s, 640x360, 25 fps, a keyframe every 2 s, each second
// a different colour with a white bar whose x is the second (so a tile shows
// which time it came from).
// Usage: swift tests/miniatura_fixture.swift <out.mov> h264|hevc
import AVFoundation
import CoreVideo

let args = CommandLine.arguments
let out = URL(fileURLWithPath: args[1])
let hevc = args.count > 2 && args[2] == "hevc"
try? FileManager.default.removeItem(at: out)
let W = 640, H = 360, FPS: Int32 = 25, SECS = 60
let w = try! AVAssetWriter(outputURL: out, fileType: .mov)
let comp: [String: Any] = [AVVideoMaxKeyFrameIntervalKey: 50, AVVideoExpectedSourceFrameRateKey: 25]
let inp = AVAssetWriterInput(mediaType: .video, outputSettings: [
  AVVideoCodecKey: hevc ? AVVideoCodecType.hevc : AVVideoCodecType.h264,
  AVVideoWidthKey: W, AVVideoHeightKey: H, AVVideoCompressionPropertiesKey: comp])
inp.expectsMediaDataInRealTime = false
let ad = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: inp, sourcePixelBufferAttributes: [
  kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA, kCVPixelBufferWidthKey as String: W, kCVPixelBufferHeightKey as String: H])
w.add(inp); w.startWriting(); w.startSession(atSourceTime: .zero)
for f in 0..<(SECS * Int(FPS)) {
  while !inp.isReadyForMoreMediaData { usleep(1000) }
  var pb: CVPixelBuffer?
  CVPixelBufferPoolCreatePixelBuffer(nil, ad.pixelBufferPool!, &pb)
  CVPixelBufferLockBaseAddress(pb!, [])
  let base = CVPixelBufferGetBaseAddress(pb!)!.assumingMemoryBound(to: UInt8.self)
  let row = CVPixelBufferGetBytesPerRow(pb!)
  let s = f / Int(FPS)
  let r = UInt8((s * 37) % 256), g = UInt8((s * 91) % 256), b = UInt8((s * 53 + 80) % 256)
  let barX = s * (W - 20) / SECS
  for y in 0..<H { for x in 0..<W {
    let p = base + y * row + x * 4
    let bar = x >= barX && x < barX + 20 && y > H / 4 && y < 3 * H / 4
    p[0] = bar ? 255 : b; p[1] = bar ? 255 : g; p[2] = bar ? 255 : r; p[3] = 255 } }
  CVPixelBufferUnlockBaseAddress(pb!, [])
  ad.append(pb!, withPresentationTime: CMTime(value: CMTimeValue(f), timescale: FPS))
}
inp.markAsFinished()
let sem = DispatchSemaphore(value: 0)
w.finishWriting { sem.signal() }
sem.wait()
if w.status != .completed { print("fixture failed: \(String(describing: w.error))"); exit(1) }
