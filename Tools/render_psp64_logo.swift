// Copyright (C) 2026 jorgechavezxyz
// Fit the project-supplied PSP64 logo into the PSP EBOOT image dimensions.
import AppKit
import Foundation

guard CommandLine.arguments.count == 3 else {
    fputs("usage: render_psp64_logo.swift <source.png> <worktree-root>\n", stderr)
    exit(2)
}

let sourceURL = URL(fileURLWithPath: CommandLine.arguments[1])
let root = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
guard let source = NSImage(contentsOf: sourceURL) else {
    fputs("could not read source logo: \(sourceURL.path)\n", stderr)
    exit(2)
}

func writeFit(width: Int, height: Int, sourceRect: NSRect, to relativePath: String) throws {
    guard let bitmap = NSBitmapImageRep(
        bitmapDataPlanes: nil,
        pixelsWide: width,
        pixelsHigh: height,
        bitsPerSample: 8,
        samplesPerPixel: 4,
        hasAlpha: true,
        isPlanar: false,
        colorSpaceName: .deviceRGB,
        bytesPerRow: 0,
        bitsPerPixel: 0
    ) else { throw NSError(domain: "PSP64Logo", code: 1) }

    NSGraphicsContext.saveGraphicsState()
    let context = NSGraphicsContext(bitmapImageRep: bitmap)!
    context.imageInterpolation = .high
    NSGraphicsContext.current = context
    NSColor.clear.setFill()
    NSRect(x: 0, y: 0, width: width, height: height).fill()

    let scale = min(CGFloat(width) / sourceRect.width, CGFloat(height) / sourceRect.height)
    let drawWidth = sourceRect.width * scale
    let drawHeight = sourceRect.height * scale
    let destination = NSRect(
        x: (CGFloat(width) - drawWidth) / 2,
        y: (CGFloat(height) - drawHeight) / 2,
        width: drawWidth,
        height: drawHeight
    )
    source.draw(in: destination, from: sourceRect, operation: .sourceOver, fraction: 1)
    context.flushGraphics()
    NSGraphicsContext.restoreGraphicsState()

    let data = bitmap.representation(using: .png, properties: [:])!
    try data.write(to: root.appendingPathComponent(relativePath), options: .atomic)
}

let fullLogo = NSRect(origin: .zero, size: source.size)
// The XMB icon uses the horizontal wordmark crop so the name remains legible
// at 144x80. The in-app splash and PBP background retain the full supplied mark.
let wordmark = NSRect(x: 360, y: 730, width: 850, height: 245)
try writeFit(width: 480, height: 272, sourceRect: fullLogo, to: "Data/Resources/logo.png")
try writeFit(width: 144, height: 80, sourceRect: wordmark, to: "Source/SysPSP/Resources/eboot_icons/icon0.png")
try writeFit(width: 480, height: 272, sourceRect: fullLogo, to: "Source/SysPSP/Resources/eboot_icons/pic1.png")
