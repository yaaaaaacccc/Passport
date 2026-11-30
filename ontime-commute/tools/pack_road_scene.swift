#!/usr/bin/env swift
import CoreGraphics
import Foundation
import ImageIO

let args = CommandLine.arguments
if args.count != 3 {
    fputs("usage: pack_road_scene.swift INPUT.png OUTPUT.rgb\n", stderr)
    exit(2)
}
let inputURL = URL(fileURLWithPath: args[1])
let outputURL = URL(fileURLWithPath: args[2])
guard let source = CGImageSourceCreateWithURL(inputURL as CFURL, nil),
      let image = CGImageSourceCreateImageAtIndex(source, 0, nil) else {
    fputs("cannot load image: \(inputURL.path)\n", stderr)
    exit(1)
}

let width = 240
let height = 320
let bytesPerRow = width * 4
let pixelCount = bytesPerRow * height
let pixels = UnsafeMutableRawPointer.allocate(byteCount: pixelCount, alignment: 4)
defer { pixels.deallocate() }
pixels.initializeMemory(as: UInt8.self, repeating: 0, count: pixelCount)
guard let colorSpace = CGColorSpace(name: CGColorSpace.sRGB),
      let context = CGContext(
        data: pixels,
        width: width,
        height: height,
        bitsPerComponent: 8,
        bytesPerRow: bytesPerRow,
        space: colorSpace,
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
      ) else {
    fputs("cannot create CoreGraphics bitmap context\n", stderr)
    exit(1)
}
context.interpolationQuality = .high
context.setFillColor(CGColor(gray: 0, alpha: 1))
context.fill(CGRect(x: 0, y: 0, width: width, height: height))
context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))

let rgba = pixels.assumingMemoryBound(to: UInt8.self)
var output = Data(capacity: width * height * 2)
for y in 0..<height {
    for x in 0..<width {
        let offset = y * bytesPerRow + x * 4
        let r = UInt16(rgba[offset])
        let g = UInt16(rgba[offset + 1])
        let b = UInt16(rgba[offset + 2])
        let rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        output.append(UInt8(rgb565 & 0xFF))
        output.append(UInt8(rgb565 >> 8))
    }
}
try output.write(to: outputURL)
print("wrote \(width)x\(height) RGB565 (\(output.count) bytes) to \(outputURL.path)")
